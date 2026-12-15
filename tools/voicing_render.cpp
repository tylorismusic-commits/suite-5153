// Suite 5153 — offline amp-only riff render for voicing comparisons
// SPDX-License-Identifier: GPL-3.0-or-later
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "dsp/engine.hpp"
#include "params.hpp"

namespace {

std::vector<float> makeRiff(double sampleRate, double seconds) {
  const std::size_t frames = static_cast<std::size_t>(sampleRate * seconds);
  std::vector<float> out(frames, 0.0f);
  const double notes[] = {82.41, 98.00, 110.00, 146.83, 82.41, 123.47};
  double t = 0.0;
  std::size_t note = 0;
  std::uint32_t rng = 0x12345678u;
  const double noteLen = 0.62;
  for (std::size_t i = 0; i < frames; ++i) {
    if (t >= noteLen) {
      t -= noteLen;
      ++note;
    }
    const double f = notes[note % (sizeof(notes) / sizeof(notes[0]))];
    const double env = std::exp(-3.4 * t) * (1.0 - std::exp(-90.0 * t));
    double v = 0.0;
    for (int h = 1; h <= 14; ++h) {
      const double hf = f * h;
      if (hf > sampleRate * 0.42) break;
      v += std::sin(6.283185307179586 * hf * t + 0.15 * h) /
           std::pow(static_cast<double>(h), 1.15);
    }
    rng = rng * 1664525u + 1013904223u;
    const double noise = (static_cast<double>(rng >> 8) / 16777216.0) - 0.5;
    const double pick = std::exp(-180.0 * t) * noise * 1.8;
    out[i] = static_cast<float>((v * 0.16 + pick) * env);
    t += 1.0 / sampleRate;
  }
  return out;
}

bool writeWav24(const std::string& path, const std::vector<float>& l,
                const std::vector<float>& r, int sampleRate) {
  std::FILE* f = std::fopen(path.c_str(), "wb");
  if (!f) return false;
  const std::uint32_t frames = static_cast<std::uint32_t>(l.size());
  const std::uint32_t dataBytes = frames * 6;
  auto u32 = [&](std::uint32_t v) { std::fwrite(&v, 4, 1, f); };
  auto u16 = [&](std::uint16_t v) { std::fwrite(&v, 2, 1, f); };
  std::fwrite("RIFF", 1, 4, f); u32(36 + dataBytes); std::fwrite("WAVEfmt ", 1, 8, f);
  u32(16); u16(1); u16(2); u32(static_cast<std::uint32_t>(sampleRate));
  u32(static_cast<std::uint32_t>(sampleRate) * 6); u16(6); u16(24);
  std::fwrite("data", 1, 4, f); u32(dataBytes);
  for (std::uint32_t i = 0; i < frames; ++i) {
    for (float v : {l[i], r[i]}) {
      v = std::clamp(v, -1.0f, 1.0f);
      const std::int32_t q = static_cast<std::int32_t>(std::lround(v * 8388607.0f));
      const unsigned char b[3] = {static_cast<unsigned char>(q & 0xFF),
                                  static_cast<unsigned char>((q >> 8) & 0xFF),
                                  static_cast<unsigned char>((q >> 16) & 0xFF)};
      std::fwrite(b, 1, 3, f);
    }
  }
  std::fclose(f);
  return true;
}

} // namespace

int main(int argc, char** argv) {
  if (argc < 4) {
    std::fprintf(stderr,
                 "usage: %s <assets> <out.wav> <clean|crunch|lead> [gain 0-10] "
                 "[bass 0-10] [mid 0-10] [treble 0-10]\n", argv[0]);
    return 2;
  }
  const std::string assets = argv[1];
  const std::string out = argv[2];
  const std::string chName = argv[3];
  const int ch = chName == "clean" ? 0 : (chName == "crunch" ? 1 : 2);

  s5153::Shared s;
  s.set(s5153::P_CHANNEL, ch);
  s.set(s5153::P_CAB_ON, 0);
  if (argc > 4) {
    if (ch == 0) s.set(s5153::P_CH1_GAIN, std::atof(argv[4]));
    else if (ch == 1) s.set(s5153::P_CH2_GAIN, std::atof(argv[4]));
    else s.set(s5153::P_CH3_GAIN, std::atof(argv[4]));
  }
  if (argc > 5) {
    if (ch < 2) s.set(s5153::P_CH12_BASS, std::atof(argv[5]));
    else s.set(s5153::P_CH3_BASS, std::atof(argv[5]));
  }
  if (argc > 6) {
    if (ch < 2) s.set(s5153::P_CH12_MID, std::atof(argv[6]));
    else s.set(s5153::P_CH3_MID, std::atof(argv[6]));
  }
  if (argc > 7) {
    if (ch < 2) s.set(s5153::P_CH12_TREBLE, std::atof(argv[7]));
    else s.set(s5153::P_CH3_TREBLE, std::atof(argv[7]));
  }

  constexpr double kSr = 48000.0;
  const std::vector<float> mono = makeRiff(kSr, 4.0);
  s5153::Engine engine;
  engine.prepare(static_cast<float>(kSr), assets);
  engine.setControls(s5153::controlsFrom(s));
  std::vector<float> l(mono.size()), r(mono.size());
  for (std::size_t i = 0; i < mono.size(); ++i) l[i] = r[i] = mono[i];
  engine.process(l.data(), r.data(), static_cast<int>(l.size()), nullptr);
  if (!writeWav24(out, l, r, static_cast<int>(kSr))) return 1;
  std::printf("wrote %s\n", out.c_str());
  return 0;
}
