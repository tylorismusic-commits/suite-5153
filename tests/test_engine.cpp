// Suite 5153 — engine and IR library smoke tests
// SPDX-License-Identifier: GPL-3.0-or-later
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "dsp/cab_engine.hpp"
#include "dsp/engine.hpp"
#include "dsp/ir_library.hpp"
#include "params.hpp"
#include "value_text.hpp"

using namespace s5153;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

static void fillDi(std::vector<float>& l, std::vector<float>& r) {
  const double sr = 48000.0;
  for (size_t i = 0; i < l.size(); ++i) {
    const double t = static_cast<double>(i) / sr;
    const double env = std::exp(-t * 2.2);
    const double x = env * (0.35 * std::sin(2.0 * M_PI * 110.0 * t) +
                            0.18 * std::sin(2.0 * M_PI * 220.0 * t) +
                            0.10 * std::sin(2.0 * M_PI * 440.0 * t));
    l[i] = r[i] = static_cast<float>(x);
  }
}

static bool finiteAndAudible(const std::vector<float>& l,
                             const std::vector<float>& r) {
  float peak = 0.0f;
  for (size_t i = 0; i < l.size(); ++i) {
    if (!std::isfinite(l[i]) || !std::isfinite(r[i])) return false;
    peak = std::max(peak, std::fabs(l[i]));
  }
  return peak > 1.0e-4f;
}

int main(int argc, char** argv) {
  const std::string assets = argc > 1 ? argv[1] : "assets";

  // Library order and both WAV formats.
  const auto irs = scanIrLibrary(assets);
  CHECK(irs.size() >= 36);
  CHECK(irs.size() > 1 && irs[0].name == "Metal Rhythm 1");
  CHECK(irs.size() > 1 && irs[1].name == "I Am Ready");
  CHECK(findIrIndex(irs, "V30 SM57 — 57") >= 0);
  std::vector<float> tk;
  std::vector<float> jester;
  CHECK(decodeIr(irs[0].path, 48000, tk));
  CHECK(!tk.empty());
  CHECK(tk.size() <= 6720);
  float maxAbs = 0.0f;
  for (float v : tk) maxAbs = std::max(maxAbs, std::fabs(v));
  CHECK(maxAbs > 0.01f);
  if (irs.size() > 9) {
    CHECK(decodeIr(irs[9].path, 48000, jester));
    CHECK(!jester.empty());
  }

  // Defaults.
  Shared s;
  Controls c = controlsFrom(s);
  CHECK(c.power);
  CHECK(c.channel == 2);
  CHECK(c.cabAOn);
  CHECK(c.cabIr[0] == 0 && c.cabIr[1] == 1);
  CHECK(!c.cabBOn);
  CHECK(c.cabAlign);
  CHECK(c.outputDb == 0.0f);
  CHECK(!c.delaySync);
  CHECK(c.delayDiv == 1);
  CHECK(!c.reverbTrail);
  CHECK(std::string(formatParamValue(s, P_CHANNEL, 2)) == "Lead");
  CHECK(std::string(formatParamValue(s, P_DELAY_TIME, 0.5)) == "510 ms");
  CHECK(std::fabs(c.compTone - 0.5f) < 1e-6f);

  // Every channel processes cleanly with every effect enabled.
  for (int ch = 0; ch < 3; ++ch) {
    Shared t;
    t.set(P_CHANNEL, ch);
    t.set(P_GATE_ON, 1);
    t.set(P_COMP_ON, 1);
    t.set(P_DRIVE_ON, 1);
    t.set(P_DELAY_ON, 1);
    t.set(P_REVERB_ON, 1);
    t.set(P_CAB_B_ON, 1);
    t.set(P_CAB_ALIGN, 1);
    Engine e;
    e.prepare(48000.0f, assets);
    e.setControls(controlsFrom(t));
    CHECK(e.latencySamples() == 128);
    std::vector<float> l(48000), r(48000);
    fillDi(l, r);
    Meters m;
    e.process(l.data(), r.data(), static_cast<int>(l.size()), &m);
    CHECK(finiteAndAudible(l, r));
    CHECK(m.inPeakLDb > -30.0f);
  }

  // Compressor TONE is a real pre-amp high-shelf, not a dead control.
  {
    auto renderComp = [&](double tone, std::vector<float>& l,
                          std::vector<float>& r) {
      Shared t;
      t.set(P_COMP_ON, 1);
      t.set(P_COMP_TONE, tone);
      Engine e;
      e.prepare(48000.0f, assets);
      e.setControls(controlsFrom(t));
      l.resize(8192);
      r.resize(8192);
      for (size_t i = 0; i < l.size(); ++i) {
        const double tt = static_cast<double>(i) / 48000.0;
        const float x = static_cast<float>(
            0.30 * std::sin(2.0 * M_PI * 4200.0 * tt) *
            std::exp(-tt * 1.5));
        l[i] = r[i] = x;
      }
      e.process(l.data(), r.data(), static_cast<int>(l.size()), nullptr);
    };
    std::vector<float> darkL, darkR, brightL, brightR;
    renderComp(0.0, darkL, darkR);
    renderComp(1.0, brightL, brightR);
    CHECK(finiteAndAudible(darkL, darkR));
    CHECK(finiteAndAudible(brightL, brightR));
    float diff = 0.0f;
    for (size_t i = 0; i < darkL.size(); ++i) {
      diff = std::max(diff, std::fabs(darkL[i] - brightL[i]));
    }
    CHECK(diff > 1.0e-3f);
  }

  // Host/manual BPM sync and Reverb Trail remain finite and audible.
  {
    Shared t;
    t.hostBpm.store(132.0f, std::memory_order_relaxed);
    t.hostTempo.store(true, std::memory_order_relaxed);
    CHECK(std::fabs(controlsFrom(t).bpm - 132.0f) < 1e-6f);
    t.set(P_DELAY_ON, 1);
    t.set(P_DELAY_SYNC, 1);
    t.set(P_DELAY_DIV, 3); // 1/16 at 132 BPM
    t.set(P_REVERB_ON, 1);
    t.set(P_REVERB_TRAIL, 1);
    Engine e;
    e.prepare(48000.0f, assets);
    e.setControls(controlsFrom(t));
    std::vector<float> l(24000), r(24000);
    fillDi(l, r);
    e.process(l.data(), r.data(), static_cast<int>(l.size()), nullptr);
    CHECK(finiteAndAudible(l, r));
    // Bypass reverb while trail is on: the tail must still be finite.
    t.set(P_REVERB_ON, 0);
    std::vector<float> l2(24000), r2(24000);
    fillDi(l2, r2);
    e.setControls(controlsFrom(t));
    e.process(l2.data(), r2.data(), static_cast<int>(l2.size()), nullptr);
    CHECK(finiteAndAudible(l2, r2));
  }

  // Power-off must be a finite, delayed dry path rather than silence.
  {
    Shared t;
    t.set(P_POWER, 0);
    Engine e;
    e.prepare(48000.0f, assets);
    e.setControls(controlsFrom(t));
    std::vector<float> l(1024), r(1024);
    fillDi(l, r);
    e.process(l.data(), r.data(), 1024, nullptr);
    CHECK(finiteAndAudible(l, r));
  }

  // All delay/reverb modes.
  for (int mode = 0; mode < 3; ++mode) {
    Shared t;
    t.set(P_DELAY_ON, 1);
    t.set(P_DELAY_MODE, mode);
    t.set(P_REVERB_ON, 1);
    t.set(P_REVERB_MODE, mode);
    Engine e;
    e.prepare(48000.0f, assets);
    e.setControls(controlsFrom(t));
    std::vector<float> l(24000), r(24000);
    fillDi(l, r);
    e.process(l.data(), r.data(), static_cast<int>(l.size()), nullptr);
    CHECK(finiteAndAudible(l, r));
  }


  // Moving amp tone and presence pots glides the filter coefficients instead
  // of stepping them (no zipper/scratch noise).
  {
    Shared t;
    Engine e;
    e.prepare(48000.0f, assets);
    e.setControls(controlsFrom(t));
    const int N = 8192;
    std::vector<float> l(N), r(N);
    for (int i = 0; i < N; ++i) {
      const double tt = static_cast<double>(i) / 48000.0;
      l[i] = r[i] = static_cast<float>(0.15 * std::sin(2.0 * M_PI * 330.0 * tt));
    }
    Meters m;
    e.process(l.data(), r.data(), N, &m);
    double steady = 0.0;
    for (int i = N - 1000; i < N; ++i) {
      steady = std::max(steady, static_cast<double>(
          std::fabs(l[i] - 2.0f * l[i - 1] + l[i - 2])));
    }
    t.set(P_CH3_TREBLE, 10.0);
    t.set(P_PRESENCE, 10.0);
    e.setControls(controlsFrom(t));
    double worst = 0.0;
    float prev = l[N - 1], prev2 = l[N - 2];
    for (int b = 0; b < 16; ++b) {
      const int B = 512;
      std::vector<float> il(B), ir(B);
      for (int j = 0; j < B; ++j) {
        const double tt = static_cast<double>(N + b * B + j) / 48000.0;
        il[j] = ir[j] = static_cast<float>(0.15 * std::sin(2.0 * M_PI * 330.0 * tt));
      }
      e.process(il.data(), ir.data(), B, &m);
      for (int j = 0; j < B; ++j) {
        const double d2 = static_cast<double>(il[j]) - 2.0 * prev + prev2;
        worst = std::max(worst, std::fabs(d2));
        prev2 = prev;
        prev = il[j];
      }
      CHECK(std::isfinite(il[0]));
    }
    CHECK(worst < steady * 8.0 + 1.0e-4);
  }

  if (failures) {
    std::fprintf(stderr, "%d failures\n", failures);
    return 1;
  }
  std::printf("s5153 engine tests passed (%zu IRs)\n", irs.size());
  return 0;
}
