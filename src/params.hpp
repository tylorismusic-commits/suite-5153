// Suite 5153 — parameter table and lock-free shared state
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>

#include "dsp/controls.hpp"

namespace s5153 {

// Parameter ids are the CLAP parameter ids and the LV2 control port order
// (port = 4 + id). Append only.
enum ParamId : uint32_t {
  P_POWER = 0,
  P_INPUT,
  P_OUTPUT,
  P_HQ,

  P_CHANNEL,
  P_CH1_GAIN,
  P_CH2_GAIN,
  P_CH12_BASS,
  P_CH12_MID,
  P_CH12_TREBLE,
  P_CH1_VOLUME,
  P_CH2_VOLUME,
  P_CH3_GAIN,
  P_CH3_BASS,
  P_CH3_MID,
  P_CH3_TREBLE,
  P_CH3_VOLUME,
  P_PRESENCE,
  P_RESONANCE,

  P_GATE_ON,
  P_GATE_THRESH,
  P_GATE_DECAY,
  P_GATE_RANGE,

  P_COMP_ON,
  P_COMP_INPUT,
  P_COMP_RATIO,
  P_COMP_ATTACK,
  P_COMP_RELEASE,
  P_COMP_OUTPUT,

  P_DRIVE_ON,
  P_DRIVE_DRIVE,
  P_DRIVE_TONE,
  P_DRIVE_LEVEL,

  P_CAB_ON,
  P_CAB_A_IR,
  P_CAB_A_LEVEL,
  P_CAB_A_PAN,
  P_CAB_A_PHASE,
  P_CAB_B_ON,
  P_CAB_B_IR,
  P_CAB_B_LEVEL,
  P_CAB_B_PAN,
  P_CAB_B_PHASE,
  P_CAB_ALIGN,

  P_DELAY_ON,
  P_DELAY_MODE,
  P_DELAY_TIME,
  P_DELAY_FEEDBACK,
  P_DELAY_TONE,
  P_DELAY_MOD,
  P_DELAY_MIX,
  P_DELAY_DRY,

  P_REVERB_ON,
  P_REVERB_MODE,
  P_REVERB_DECAY,
  P_REVERB_TONE,
  P_REVERB_MIX,

  // UI-only memory: the last selected Ch 1/2 channel. Kept as a hidden
  // parameter so it survives host state save/restore while Ch 3 is active.
  P_LAST12,

  P_DELAY_SYNC,
  P_DELAY_DIV,
  P_BPM,
  P_REVERB_TRAIL,
  P_COMP_TONE,

  P_COUNT
};

struct Labels {
  const char* const* names = nullptr;
  int count = 0;
};

template <size_t N>
constexpr Labels labelsOf(const char* const (&arr)[N]) noexcept {
  return Labels{arr, static_cast<int>(N)};
}

// One table drives DSP, CLAP parameters, the editor and LV2 metadata.
struct ParamSpec {
  const char* symbol;
  const char* name;
  const char* module;
  double min;
  double max;
  double def;
  bool stepped;
  bool hidden;
  bool toggled;
  const char* unit;
  Labels labels;
};

inline constexpr const char* kChannelLabels[] = {"Clean", "Crunch", "Lead"};
inline constexpr const char* kDelayModeLabels[] = {"Tape", "Analog", "Digital"};
inline constexpr const char* kReverbModeLabels[] = {"Plate", "Room", "Spring"};
inline constexpr const char* kDivLabels[] = {"1/4", "1/8", "1/8.", "1/16"};

inline constexpr ParamSpec kParamSpecs[P_COUNT] = {
    {"power", "Power", "Global", 0, 1, 1, true, false, true, nullptr, {}},
    {"input", "Input", "Global", -18, 18, 0, false, false, false, "dB", {}},
    {"output", "Output", "Global", -18, 18, 0, false, false, false, "dB", {}},
    {"hq", "HQ 4x", "Global", 0, 1, 0, true, false, true, nullptr, {}},

    {"channel", "Channel", "Amp", 0, 2, 2, true, false, false, nullptr,
     labelsOf(kChannelLabels)},
    {"ch1_gain", "Ch 1 Gain", "Amp", 0, 10, 4.5, false, false, false, nullptr, {}},
    {"ch2_gain", "Ch 2 Gain", "Amp", 0, 10, 5.5, false, false, false, nullptr, {}},
    {"ch12_bass", "Ch 1/2 Low", "Amp", 0, 10, 5.0, false, false, false, nullptr, {}},
    {"ch12_mid", "Ch 1/2 Mid", "Amp", 0, 10, 5.0, false, false, false, nullptr, {}},
    {"ch12_treble", "Ch 1/2 High", "Amp", 0, 10, 5.5, false, false, false, nullptr, {}},
    {"ch1_volume", "Ch 1 Volume", "Amp", 0, 10, 6.0, false, false, false, nullptr, {}},
    {"ch2_volume", "Ch 2 Volume", "Amp", 0, 10, 5.0, false, false, false, nullptr, {}},
    {"ch3_gain", "Ch 3 Gain", "Amp", 0, 10, 5.5, false, false, false, nullptr, {}},
    {"ch3_bass", "Ch 3 Low", "Amp", 0, 10, 5.5, false, false, false, nullptr, {}},
    {"ch3_mid", "Ch 3 Mid", "Amp", 0, 10, 4.2, false, false, false, nullptr, {}},
    {"ch3_treble", "Ch 3 High", "Amp", 0, 10, 5.5, false, false, false, nullptr, {}},
    {"ch3_volume", "Ch 3 Volume", "Amp", 0, 10, 5.0, false, false, false, nullptr, {}},
    {"presence", "Presence", "Amp", 0, 10, 5.0, false, false, false, nullptr, {}},
    {"resonance", "Resonance", "Amp", 0, 10, 5.0, false, false, false, nullptr, {}},

    {"gate_on", "Gate On", "Pedals", 0, 1, 0, true, false, true, nullptr, {}},
    {"gate_thresh", "Gate Threshold", "Pedals", 0, 1, 0.50, false, false, false, "%", {}},
    {"gate_decay", "Gate Decay", "Pedals", 0, 1, 0.35, false, false, false, "%", {}},
    {"gate_range", "Gate Range", "Pedals", 0, 1, 0.60, false, true, false, "%", {}},
    {"comp_on", "Comp On", "Pedals", 0, 1, 0, true, false, true, nullptr, {}},
    {"comp_input", "Comp Input", "Pedals", 0, 1, 0.35, false, true, false, "%", {}},
    {"comp_ratio", "Comp Sustain", "Pedals", 0, 1, 0.45, false, false, false, "%", {}},
    {"comp_attack", "Comp Attack", "Pedals", 0, 1, 0.15, false, false, false, "%", {}},
    {"comp_release", "Comp Release", "Pedals", 0, 1, 0.30, false, true, false, "%", {}},
    {"comp_output", "Comp Level", "Pedals", 0, 1, 0.50, false, false, false, "%", {}},
    {"drive_on", "808 On", "Pedals", 0, 1, 0, true, false, true, nullptr, {}},
    {"drive_drive", "808 Drive", "Pedals", 0, 1, 0.28, false, false, false, "%", {}},
    {"drive_tone", "808 Tone", "Pedals", 0, 1, 0.50, false, false, false, "%", {}},
    {"drive_level", "808 Level", "Pedals", 0, 1, 0.55, false, false, false, "%", {}},

    {"cab_a_on", "Cab A On", "Cab", 0, 1, 1, true, false, true, nullptr, {}},
    {"cab_a_ir", "IR A", "Cab", 0, 127, 0, true, false, false, nullptr, {}},
    {"cab_a_level", "IR A Level", "Cab", -24, 6, 0, false, false, false, "dB", {}},
    {"cab_a_pan", "IR A Pan", "Cab", -100, 100, 0, false, false, false, "%", {}},
    {"cab_a_phase", "IR A Phase", "Cab", 0, 1, 0, true, false, true, nullptr, {}},
    {"cab_b_on", "Cab B On", "Cab", 0, 1, 0, true, false, true, nullptr, {}},
    {"cab_b_ir", "IR B", "Cab", 0, 127, 1, true, false, false, nullptr, {}},
    {"cab_b_level", "IR B Level", "Cab", -24, 6, 0, false, false, false, "dB", {}},
    {"cab_b_pan", "IR B Pan", "Cab", -100, 100, 0, false, false, false, "%", {}},
    {"cab_b_phase", "IR B Phase", "Cab", 0, 1, 0, true, false, true, nullptr, {}},
    {"cab_align", "Auto-Align", "Cab", 0, 1, 1, true, false, true, nullptr, {}},

    {"delay_on", "Delay On", "Delay", 0, 1, 0, true, false, true, nullptr, {}},
    {"delay_mode", "Delay Type", "Delay", 0, 2, 0, true, true, false, nullptr,
     labelsOf(kDelayModeLabels)},
    {"delay_time", "Time", "Delay", 0, 1, 0.38, false, false, false, "ms", {}},
    {"delay_feedback", "Feedback", "Delay", 0, 1, 0.42, false, false, false, "%", {}},
    {"delay_tone", "Delay Tone", "Delay", 0, 1, 0.45, false, true, false, "%", {}},
    {"delay_mod", "Delay Wow", "Delay", 0, 1, 0.20, false, true, false, "%", {}},
    {"delay_mix", "Wet", "Delay", 0, 1, 0.25, false, false, false, "%", {}},
    {"delay_dry", "Dry", "Delay", 0, 1, 1.00, false, false, false, "%", {}},

    {"reverb_on", "Reverb On", "Reverb", 0, 1, 0, true, false, true, nullptr, {}},
    {"reverb_mode", "Reverb Type", "Reverb", 0, 2, 0, true, true, false, nullptr,
     labelsOf(kReverbModeLabels)},
    {"reverb_decay", "Decay", "Reverb", 0, 1, 0.40, false, false, false, "%", {}},
    {"reverb_tone", "Reverb Tone", "Reverb", 0, 1, 0.55, false, true, false, "%", {}},
    {"reverb_mix", "Reverb", "Reverb", 0, 1, 0.28, false, false, false, "%", {}},

    {"last12", "Last 1/2 Channel", "Amp", 0, 1, 0, true, true, false, nullptr, {}},

    {"delay_sync", "Delay Sync", "Delay", 0, 1, 0, true, false, true, nullptr, {}},
    {"delay_div", "Delay Division", "Delay", 0, 3, 1, true, false, false, nullptr,
     labelsOf(kDivLabels)},
    {"bpm", "BPM", "Delay", 40, 240, 120, false, false, false, "BPM", {}},
    {"reverb_trail", "Reverb Trail", "Reverb", 0, 1, 0, true, false, true, nullptr, {}},
    {"comp_tone", "Comp Tone", "Pedals", 0, 1, 0.50, false, false, false, "%", {}},
};

static_assert(sizeof(kParamSpecs) / sizeof(kParamSpecs[0]) == P_COUNT,
              "kParamSpecs must cover every parameter id");

inline double clampParam(uint32_t p, double v) noexcept {
  const ParamSpec& s = kParamSpecs[p];
  v = std::clamp(v, s.min, s.max);
  if (s.stepped) {
    v = static_cast<double>(std::lround(v));
  }
  return v;
}

class Shared {
public:
  Shared() {
    for (uint32_t p = 0; p < P_COUNT; ++p) {
      values_[p].store(kParamSpecs[p].def, std::memory_order_relaxed);
      dirty_[p].store(false, std::memory_order_relaxed);
    }
    inPeakLDb.store(-120.0f, std::memory_order_relaxed);
    inPeakRDb.store(-120.0f, std::memory_order_relaxed);
    outPeakLDb.store(-120.0f, std::memory_order_relaxed);
    outPeakRDb.store(-120.0f, std::memory_order_relaxed);
    hostBpm.store(120.0f, std::memory_order_relaxed);
    hostTempo.store(false, std::memory_order_relaxed);
  }

  double get(uint32_t p) const noexcept {
    return values_[p].load(std::memory_order_relaxed);
  }

  void set(uint32_t p, double v) noexcept {
    if (p >= P_COUNT || !std::isfinite(v)) return;
    v = clampParam(p, v);
    values_[p].store(v, std::memory_order_relaxed);
    dirty_[p].store(true, std::memory_order_release);
  }

  void setFromHost(uint32_t p, double v) noexcept {
    if (p >= P_COUNT || !std::isfinite(v)) return;
    values_[p].store(clampParam(p, v), std::memory_order_relaxed);
  }

  bool takeDirty(uint32_t p) noexcept {
    return dirty_[p].exchange(false, std::memory_order_acquire);
  }

  bool isDirty(uint32_t p) const noexcept {
    return dirty_[p].load(std::memory_order_acquire);
  }

  bool anyDirty() const noexcept {
    for (uint32_t p = 0; p < P_COUNT; ++p) {
      if (dirty_[p].load(std::memory_order_acquire)) return true;
    }
    return false;
  }

  std::atomic<float> inPeakLDb;
  std::atomic<float> inPeakRDb;
  std::atomic<float> outPeakLDb;
  std::atomic<float> outPeakRDb;
  std::atomic<float> hostBpm;
  std::atomic<bool> hostTempo;
  std::atomic<uint32_t> irRevision{0};

private:
  std::atomic<double> values_[P_COUNT];
  std::atomic<bool> dirty_[P_COUNT];
};

inline float clamp01(double v) noexcept {
  return static_cast<float>(std::clamp(v, 0.0, 1.0));
}

inline Controls controlsFrom(const Shared& s) noexcept {
  Controls c;
  c.power = s.get(P_POWER) > 0.5;
  c.hq = s.get(P_HQ) > 0.5;
  c.inputDb = static_cast<float>(s.get(P_INPUT));
  c.outputDb = static_cast<float>(s.get(P_OUTPUT));
  c.channel = std::clamp(static_cast<int>(std::lround(s.get(P_CHANNEL))), 0, 2);

  c.chGain[0] = clamp01(s.get(P_CH1_GAIN) / 10.0);
  c.chGain[1] = clamp01(s.get(P_CH2_GAIN) / 10.0);
  c.chGain[2] = clamp01(s.get(P_CH3_GAIN) / 10.0);
  c.chVolume[0] = clamp01(s.get(P_CH1_VOLUME) / 10.0);
  c.chVolume[1] = clamp01(s.get(P_CH2_VOLUME) / 10.0);
  c.chVolume[2] = clamp01(s.get(P_CH3_VOLUME) / 10.0);
  c.ch12Bass = clamp01(s.get(P_CH12_BASS) / 10.0);
  c.ch12Mid = clamp01(s.get(P_CH12_MID) / 10.0);
  c.ch12Treble = clamp01(s.get(P_CH12_TREBLE) / 10.0);
  c.ch3Bass = clamp01(s.get(P_CH3_BASS) / 10.0);
  c.ch3Mid = clamp01(s.get(P_CH3_MID) / 10.0);
  c.ch3Treble = clamp01(s.get(P_CH3_TREBLE) / 10.0);
  c.presence = clamp01(s.get(P_PRESENCE) / 10.0);
  c.resonance = clamp01(s.get(P_RESONANCE) / 10.0);

  c.gateOn = s.get(P_GATE_ON) > 0.5;
  c.gateThreshold = clamp01(s.get(P_GATE_THRESH));
  c.gateDecay = clamp01(s.get(P_GATE_DECAY));
  c.gateRange = clamp01(s.get(P_GATE_RANGE));

  c.compOn = s.get(P_COMP_ON) > 0.5;
  c.compInput = clamp01(s.get(P_COMP_INPUT));
  c.compRatio = clamp01(s.get(P_COMP_RATIO));
  c.compAttack = clamp01(s.get(P_COMP_ATTACK));
  c.compRelease = clamp01(s.get(P_COMP_RELEASE));
  c.compOutput = clamp01(s.get(P_COMP_OUTPUT));
  c.compTone = clamp01(s.get(P_COMP_TONE));

  c.driveOn = s.get(P_DRIVE_ON) > 0.5;
  c.drive808 = clamp01(s.get(P_DRIVE_DRIVE));
  c.driveTone = clamp01(s.get(P_DRIVE_TONE));
  c.driveLevel = clamp01(s.get(P_DRIVE_LEVEL));

  c.cabAOn = s.get(P_CAB_ON) > 0.5;
  c.cabIr[0] = std::clamp(static_cast<int>(std::lround(s.get(P_CAB_A_IR))), 0, 127);
  c.cabIr[1] = std::clamp(static_cast<int>(std::lround(s.get(P_CAB_B_IR))), 0, 127);
  c.cabLevel[0] = static_cast<float>(s.get(P_CAB_A_LEVEL));
  c.cabLevel[1] = static_cast<float>(s.get(P_CAB_B_LEVEL));
  c.cabPan[0] = clamp01((s.get(P_CAB_A_PAN) + 100.0) / 200.0) * 2.0f - 1.0f;
  c.cabPan[1] = clamp01((s.get(P_CAB_B_PAN) + 100.0) / 200.0) * 2.0f - 1.0f;
  c.cabPhase[0] = s.get(P_CAB_A_PHASE) > 0.5;
  c.cabPhase[1] = s.get(P_CAB_B_PHASE) > 0.5;
  c.cabBOn = s.get(P_CAB_B_ON) > 0.5;
  c.cabAlign = s.get(P_CAB_ALIGN) > 0.5;

  c.delayOn = s.get(P_DELAY_ON) > 0.5;
  c.delayMode = std::clamp(static_cast<int>(std::lround(s.get(P_DELAY_MODE))), 0, 2);
  c.delayTime = clamp01(s.get(P_DELAY_TIME));
  c.delayFeedback = clamp01(s.get(P_DELAY_FEEDBACK));
  c.delayTone = clamp01(s.get(P_DELAY_TONE));
  c.delayMod = clamp01(s.get(P_DELAY_MOD));
  c.delayMix = clamp01(s.get(P_DELAY_MIX));
  c.delayDry = clamp01(s.get(P_DELAY_DRY));
  c.delaySync = s.get(P_DELAY_SYNC) > 0.5;
  c.delayDiv = std::clamp(static_cast<int>(std::lround(s.get(P_DELAY_DIV))), 0, 3);
  {
    float bpm = s.get(P_BPM);
    if (s.hostTempo.load(std::memory_order_relaxed)) {
      const float hb = s.hostBpm.load(std::memory_order_relaxed);
      if (std::isfinite(hb) && hb > 20.0f && hb < 400.0f) bpm = hb;
    }
    if (!std::isfinite(bpm) || bpm < 20.0f) bpm = 120.0f;
    c.bpm = std::clamp(bpm, 20.0f, 400.0f);
  }

  c.reverbOn = s.get(P_REVERB_ON) > 0.5;
  c.reverbTrail = s.get(P_REVERB_TRAIL) > 0.5;
  c.reverbMode = std::clamp(static_cast<int>(std::lround(s.get(P_REVERB_MODE))), 0, 2);
  c.reverbDecay = clamp01(s.get(P_REVERB_DECAY));
  c.reverbTone = clamp01(s.get(P_REVERB_TONE));
  c.reverbMix = clamp01(s.get(P_REVERB_MIX));

  c.irRevision = s.irRevision.load(std::memory_order_relaxed);
  return c;
}

} // namespace s5153
