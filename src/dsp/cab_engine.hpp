// Suite 5153 — dual real-IR cabinet section
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include <samplerate.h>

#include "amp/cab_convolver.hpp"
#include "amp/wav.hpp"
#include "dsp/cab_convolver.hpp"
#include "dsp/controls.hpp"
#include "dsp/ir_library.hpp"

namespace s5153 {

inline int wavSampleRate(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return 0;
  char riff[12] = {};
  if (!in.read(riff, 12) || std::memcmp(riff, "RIFF", 4) != 0 ||
      std::memcmp(riff + 8, "WAVE", 4) != 0) {
    return 0;
  }
  while (in) {
    char chunk[8] = {};
    if (!in.read(chunk, 8)) break;
    const uint32_t size = static_cast<uint32_t>(
        static_cast<unsigned char>(chunk[4])) |
        (static_cast<uint32_t>(static_cast<unsigned char>(chunk[5])) << 8) |
        (static_cast<uint32_t>(static_cast<unsigned char>(chunk[6])) << 16) |
        (static_cast<uint32_t>(static_cast<unsigned char>(chunk[7])) << 24);
    if (std::memcmp(chunk, "fmt ", 4) == 0) {
      unsigned char fmt[16] = {};
      if (size < 16 || !in.read(reinterpret_cast<char*>(fmt), 16)) return 0;
      return static_cast<int>(static_cast<uint32_t>(fmt[4]) |
                              (static_cast<uint32_t>(fmt[5]) << 8) |
                              (static_cast<uint32_t>(fmt[6]) << 16) |
                              (static_cast<uint32_t>(fmt[7]) << 24));
    }
    in.seekg(static_cast<std::streamoff>(size + (size & 1u)), std::ios::cur);
  }
  return 0;
}

// Decode a WAV IR to a mono, sample-rate-correct, 1 kHz-normalised impulse.
// The TK pack is 44.1 kHz/24-bit/stereo and the Jester pack is 48/96 kHz
// mono, so this deliberately accepts both and keeps a time-based tail.
inline bool decodeIr(const std::string& path, int targetRate,
                     std::vector<float>& out) {
  if (targetRate <= 0) return false;
  const int rate = wavSampleRate(path);
  if (rate <= 0) return false;
  std::vector<float> raw;
  if (!amp::readWavMono(path, raw, 0) || raw.empty()) return false;

  std::vector<float> atRate;
  if (rate != targetRate) {
    const double ratio = static_cast<double>(targetRate) / rate;
    const size_t outN = static_cast<size_t>(std::llround(raw.size() * ratio));
    if (outN == 0) return false;
    atRate.resize(outN);
    SRC_DATA data{};
    data.data_in = raw.data();
    data.input_frames = static_cast<long>(raw.size());
    data.data_out = atRate.data();
    data.output_frames = static_cast<long>(outN);
    data.src_ratio = ratio;
    data.end_of_input = 1;
    if (src_simple(&data, SRC_SINC_FASTEST, 1) != 0 || data.output_frames_gen <= 0) {
      // Fall back to linear interpolation if libsamplerate rejects the file.
      for (size_t i = 0; i < outN; ++i) {
        const double pos = static_cast<double>(i) * rate / targetRate;
        const size_t i0 = static_cast<size_t>(pos);
        const float a = raw[std::min(i0, raw.size() - 1)];
        const float b = raw[std::min(i0 + 1, raw.size() - 1)];
        atRate[i] = static_cast<float>(a + (b - a) * (pos - i0));
      }
    } else {
      atRate.resize(static_cast<size_t>(data.output_frames_gen));
    }
  } else {
    atRate = std::move(raw);
  }

  if (atRate.empty()) return false;
  const size_t cap = std::min<size_t>(
      static_cast<size_t>(cab::PartitionedConvolver::kMaxTaps),
      static_cast<size_t>(std::max(1024, static_cast<int>(targetRate * 0.14f))));
  if (atRate.size() > cap) {
    const int fade = 64;
    for (int i = 0; i < fade && static_cast<size_t>(i) < atRate.size(); ++i) {
      atRate[cap - 1 - static_cast<size_t>(i)] *=
          static_cast<float>(i) / static_cast<float>(fade);
    }
    atRate.resize(cap);
  }
  amp::normalizeIrAt1k(atRate, targetRate);
  out = std::move(atRate);
  return true;
}

struct CabSettings {
  bool on = true;
  int ir[2] = {0, 1};
  float levelDb[2] = {0.0f, 0.0f};
  float pan[2] = {0.0f, 0.0f};
  bool phase[2] = {false, false};
  bool bOn = false;
  bool align = true;
};

class CabEngine {
public:
  static constexpr int kLatency = cab::PartitionedConvolver::kBlock;

  void prepare(float sampleRate, const std::string& resourceDir) {
    sr_ = sampleRate > 0.0f ? sampleRate : 48000.0f;
    targetRate_ = static_cast<int>(std::lround(sr_));
    resourceDir_ = resourceDir;
    smooth_ = 1.0f - std::exp(-1.0f / (0.015f * sr_));
    for (auto& conv : conv_) conv.prepare();
    for (int i = 0; i < 2; ++i) {
      conv_[i].setIR(nullptr, 0);
      loadedIndex_[i] = -2;
      hasIr_[i] = false;
      gainL_[i] = gainR_[i] = 1.0f;
      targetL_[i] = targetR_[i] = 1.0f;
    }
    lastRevision_ = 0xffffffffu;
    cfg_ = CabSettings{};
    entries_.clear();
    scanned_ = false;
    active_ = false;
    forceReload_ = true;
    apply(cfg_);
  }

  void reset() {
    for (auto& conv : conv_) conv.reset();
  }

  void setConfig(const CabSettings& c) {
    if (!sameConfig(c, cfg_) || forceReload_) {
      apply(c);
    }
  }

  bool active() const noexcept { return active_; }

  void process(float& l, float& r) noexcept {
    if (!active_) return;
    const float in = 0.5f * (l + r);
    float outL = 0.0f;
    float outR = 0.0f;
    bool any = false;
    for (int s = 0; s < 2; ++s) {
      if (!enabled_[s] || !hasIr_[s]) continue;
      gainL_[s] += (targetL_[s] - gainL_[s]) * smooth_;
      gainR_[s] += (targetR_[s] - gainR_[s]) * smooth_;
      const float y = conv_[s].process(in);
      outL += y * gainL_[s];
      outR += y * gainR_[s];
      any = true;
    }
    if (any) {
      l = outL;
      r = outR;
    }
  }

private:
  static bool sameConfig(const CabSettings& a, const CabSettings& b) noexcept {
    if (a.on != b.on || a.bOn != b.bOn || a.align != b.align) return false;
    for (int i = 0; i < 2; ++i) {
      if (a.ir[i] != b.ir[i] || a.phase[i] != b.phase[i]) return false;
      if (std::fabs(a.levelDb[i] - b.levelDb[i]) > 1e-4f) return false;
      if (std::fabs(a.pan[i] - b.pan[i]) > 1e-4f) return false;
    }
    return true;
  }

  void apply(const CabSettings& c) {
    cfg_ = c;
    forceReload_ = false;
    if (!scanned_) {
      entries_ = scanIrLibrary(resourceDir_);
      scanned_ = true;
      for (int i = 0; i < 2; ++i) loadedIndex_[i] = -2;
    }
    for (int s = 0; s < 2; ++s) {
      if (loadedIndex_[s] != c.ir[s]) {
        loadedIndex_[s] = c.ir[s];
        base_[s].clear();
        hasIr_[s] = false;
        if (c.ir[s] >= 0 && c.ir[s] < static_cast<int>(entries_.size())) {
          hasIr_[s] = decodeIr(entries_[static_cast<size_t>(c.ir[s])].path,
                               targetRate_, base_[s]);
        }
      }
    }
    rebuildIRs();
  }

  void rebuildIRs() {
    const bool enabled0 = cfg_.on;
    const bool enabled1 = cfg_.on && cfg_.bOn;
    enabled_[0] = enabled0;
    enabled_[1] = enabled1;
    const bool has0 = enabled0 && hasIr_[0] && !base_[0].empty();
    const bool has1 = enabled1 && hasIr_[1] && !base_[1].empty();
    active_ = has0 || has1;

    int peaks[2] = {-1, -1};
    int target = -1;
    for (int s = 0; s < 2; ++s) {
      if (!enabled_[s] || !hasIr_[s] || base_[s].empty()) continue;
      int peak = 0;
      float peakValue = 0.0f;
      for (size_t i = 0; i < base_[s].size(); ++i) {
        const float a = std::fabs(base_[s][i]);
        if (a > peakValue) {
          peakValue = a;
          peak = static_cast<int>(i);
        }
      }
      peaks[s] = peak;
      target = std::max(target, peak);
    }

    for (int s = 0; s < 2; ++s) {
      if (!enabled_[s] || !hasIr_[s] || base_[s].empty()) {
        conv_[s].setIR(nullptr, 0);
      } else {
        int shift = 0;
        if (cfg_.align && has0 && has1 && peaks[s] >= 0 && target > peaks[s]) {
          shift = target - peaks[s];
        }
        if (shift > 0) {
          const size_t n = std::min<size_t>(
              static_cast<size_t>(cab::PartitionedConvolver::kMaxTaps),
              base_[s].size() + static_cast<size_t>(shift));
          std::vector<float> shifted(n, 0.0f);
          const size_t copy = std::min(base_[s].size(),
                                       n - static_cast<size_t>(shift));
          std::copy(base_[s].begin(), base_[s].begin() +
                                          static_cast<std::ptrdiff_t>(copy),
                    shifted.begin() + shift);
          conv_[s].setIR(shifted.data(), static_cast<int>(shifted.size()));
        } else {
          conv_[s].setIR(base_[s].data(), static_cast<int>(base_[s].size()));
        }
      }
      const float p = std::clamp(cfg_.pan[s], -1.0f, 1.0f);
      const float level =
          std::pow(10.0f, std::clamp(cfg_.levelDb[s], -48.0f, 12.0f) * 0.05f);
      const float phase = cfg_.phase[s] ? -1.0f : 1.0f;
      targetL_[s] = level * std::sqrt(std::max(0.0f, 0.5f * (1.0f - p))) * phase;
      targetR_[s] = level * std::sqrt(std::max(0.0f, 0.5f * (1.0f + p))) * phase;
    }
  }

public:
  // Called by Engine when Shared::irRevision changes.  Marks the next
  // setConfig for a rescan; this is not audio-thread allocation-free either,
  // but import is a rare user action.
  void notifyRevision(uint32_t revision) {
    if (revision != lastRevision_) {
      lastRevision_ = revision;
      scanned_ = false;
      entries_.clear();
      for (int i = 0; i < 2; ++i) loadedIndex_[i] = -2;
      forceReload_ = true;
    }
  }

private:
  float sr_ = 48000.0f;
  int targetRate_ = 48000;
  std::string resourceDir_;
  std::vector<IrEntry> entries_;
  std::vector<float> base_[2];
  cab::PartitionedConvolver conv_[2];
  bool hasIr_[2] = {false, false};
  bool enabled_[2] = {false, false};
  int loadedIndex_[2] = {-2, -2};
  float gainL_[2] = {1.0f, 1.0f};
  float gainR_[2] = {1.0f, 1.0f};
  float targetL_[2] = {1.0f, 1.0f};
  float targetR_[2] = {1.0f, 1.0f};
  float smooth_ = 0.001f;
  bool active_ = false;
  bool scanned_ = false;
  bool forceReload_ = true;
  uint32_t lastRevision_ = 0xffffffffu;
  CabSettings cfg_;
};

} // namespace s5153
