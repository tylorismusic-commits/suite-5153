// Suite 5153 — offline render for smoke tests and voicing work
// SPDX-License-Identifier: GPL-3.0-or-later
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

#include "dsp/engine.hpp"
#include "params.hpp"

static void writeWav16(const std::string& path, const std::vector<float>& l,
                       const std::vector<float>& r, int rate) {
  std::ofstream out(path, std::ios::binary);
  const uint32_t frames = static_cast<uint32_t>(l.size());
  const uint32_t dataBytes = frames * 2 * 2;
  auto u32 = [&](uint32_t v) { out.write(reinterpret_cast<const char*>(&v), 4); };
  auto u16 = [&](uint16_t v) { out.write(reinterpret_cast<const char*>(&v), 2); };
  out.write("RIFF", 4); u32(36 + dataBytes); out.write("WAVE", 4);
  out.write("fmt ", 4); u32(16); u16(1); u16(2); u32(static_cast<uint32_t>(rate));
  u32(static_cast<uint32_t>(rate * 4)); u16(4); u16(16);
  out.write("data", 4); u32(dataBytes);
  for (uint32_t i = 0; i < frames; ++i) {
    auto s16 = [](float v) {
      const float c = std::max(-1.0f, std::min(1.0f, v));
      return static_cast<int16_t>(std::lround(c * 32767.0f));
    };
    const int16_t a = s16(l[i]);
    const int16_t b = s16(r[i]);
    out.write(reinterpret_cast<const char*>(&a), 2);
    out.write(reinterpret_cast<const char*>(&b), 2);
  }
}

int main(int argc, char** argv) {
  if (argc < 3) {
    std::fprintf(stderr, "usage: %s <assets> <out.wav> [channel 0-2] [allfx 0|1]\n", argv[0]);
    return 2;
  }
  const std::string assets = argv[1];
  const std::string out = argv[2];
  const int channel = argc > 3 ? std::atoi(argv[3]) : 2;
  const bool allFx = argc > 4 ? std::atoi(argv[4]) != 0 : false;

  s5153::Shared shared;
  shared.set(s5153::P_CHANNEL, channel);
  if (allFx) {
    shared.set(s5153::P_GATE_ON, 1);
    shared.set(s5153::P_COMP_ON, 1);
    shared.set(s5153::P_DRIVE_ON, 1);
    shared.set(s5153::P_DELAY_ON, 1);
    shared.set(s5153::P_REVERB_ON, 1);
  }
  s5153::Engine engine;
  engine.prepare(48000.0f, assets);
  engine.setControls(s5153::controlsFrom(shared));

  const int n = 48000 * 2;
  std::vector<float> l(n), r(n);
  for (int i = 0; i < n; ++i) {
    const double t = static_cast<double>(i) / 48000.0;
    const double env = std::exp(-t * 1.8) * (0.55 + 0.45 * std::sin(t * 3.1));
    const double x = env * (0.34 * std::sin(2 * M_PI * 110 * t) +
                            0.17 * std::sin(2 * M_PI * 220 * t) +
                            0.09 * std::sin(2 * M_PI * 440 * t));
    l[i] = r[i] = static_cast<float>(x);
  }
  s5153::Meters m;
  engine.process(l.data(), r.data(), n, &m);
  writeWav16(out, l, r, 48000);
  std::printf("wrote %s (in %.1f dB, out %.1f dB)\n", out.c_str(), m.inPeakLDb, m.outPeakLDb);
  return 0;
}
