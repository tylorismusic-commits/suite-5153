// Suite 5153 — editor interaction tests (no X server required)
// SPDX-License-Identifier: GPL-3.0-or-later
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <unistd.h>

#include "params.hpp"
#include "ui/panel.hpp"

using namespace s5153;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

static void click(Panel& panel, Shared& s, PanelState& st, double x, double y) {
  panel.pointerDown(s, st, x, y, false);
  panel.pointerUp();
}

int main(int argc, char** argv) {
  const std::string assets = argc > 1 ? argv[1] : "assets";
  Shared s;
  Panel panel;
  panel.loadFont(assets);
  PanelState st;
  panel.tick(s, st);

  auto drag = [&](double x, double y, double dy) {
    panel.pointerDown(s, st, x, y, false);
    panel.pointerMove(s, st, x, y - dy, false);
    panel.pointerUp();
  };

  // Channel tabs and return-to-last-1/2 logic.
  CHECK(std::lround(s.get(P_CHANNEL)) == 2);
  CHECK(std::lround(st.last12) == 0);
  CHECK(std::lround(s.get(P_LAST12)) == 0);
  click(panel, s, st, 800, 165);   // CH 2 Crunch
  CHECK(std::lround(s.get(P_CHANNEL)) == 1);
  CHECK(std::lround(s.get(P_LAST12)) == 1);
  click(panel, s, st, 1074, 165);  // CH 3 Lead
  CHECK(std::lround(s.get(P_CHANNEL)) == 2);
  CHECK(std::lround(s.get(P_LAST12)) == 1);
  // Face SELECT buttons: positioned at the physical switches on the sheet.
  click(panel, s, st, 732, 694);   // ONE / TWO
  CHECK(std::lround(s.get(P_CHANNEL)) == 1);
  click(panel, s, st, 1242, 693);  // THREE
  CHECK(std::lround(s.get(P_CHANNEL)) == 2);
  click(panel, s, st, 732, 694);
  CHECK(std::lround(s.get(P_CHANNEL)) == 1);
  click(panel, s, st, 732, 694);
  CHECK(std::lround(s.get(P_CHANNEL)) == 0);
  CHECK(std::lround(s.get(P_LAST12)) == 0);

  // Ch 3 face Gain is independent.
  const double oldGain3 = s.get(P_CH3_GAIN);
  drag(794, 717, 60);
  CHECK(s.get(P_CH3_GAIN) > oldGain3 + 1.5);
  CHECK(st.activeParam == P_CH3_GAIN);

  // Sub-deadzone jitter never nudges a knob; two clean clicks reset it.
  {
    const double before = s.get(P_CH3_MID);
    panel.pointerDown(s, st, 990, 717, false);
    panel.pointerMove(s, st, 990, 715.5, false);
    panel.pointerUp();
    CHECK(std::fabs(s.get(P_CH3_MID) - before) < 1e-9);
    s.set(P_CH3_MID, 9.0);
    click(panel, s, st, 990, 717);
    click(panel, s, st, 990, 717);
    CHECK(std::fabs(s.get(P_CH3_MID) - 4.2) < 1e-6);
  }

  // Shared Gain/Volume shafts: wired to Ch 1 while Ch 1 is active...
  const double c1 = s.get(P_CH1_GAIN), c2 = s.get(P_CH2_GAIN);
  drag(278, 717, 60);
  CHECK(s.get(P_CH1_GAIN) > c1 + 1.5);
  CHECK(std::fabs(s.get(P_CH2_GAIN) - c2) < 1e-9);
  const double v1 = s.get(P_CH1_VOLUME), v2 = s.get(P_CH2_VOLUME);
  drag(674, 717, 60);
  CHECK(s.get(P_CH1_VOLUME) > v1 + 1.5);
  CHECK(std::fabs(s.get(P_CH2_VOLUME) - v2) < 1e-9);

  // ...then wired to Ch 2 after selecting Crunch...
  click(panel, s, st, 800, 165);
  CHECK(std::lround(s.get(P_CHANNEL)) == 1);
  const double c1b = s.get(P_CH1_GAIN), c2b = s.get(P_CH2_GAIN);
  drag(278, 717, 60);
  CHECK(s.get(P_CH2_GAIN) > c2b + 1.5);
  CHECK(std::fabs(s.get(P_CH1_GAIN) - c1b) < 1e-9);

  // ...and remains wired to Ch 2 while Ch 3 is active.
  click(panel, s, st, 1074, 165);
  CHECK(std::lround(s.get(P_CHANNEL)) == 2);
  CHECK(std::lround(s.get(P_LAST12)) == 1);
  const double c1c = s.get(P_CH1_GAIN), c2c = s.get(P_CH2_GAIN);
  drag(278, 717, -40);
  CHECK(s.get(P_CH2_GAIN) < c2c - 0.5);
  CHECK(std::fabs(s.get(P_CH1_GAIN) - c1c) < 1e-9);

  // Selecting Clean then Lead leaves the shared shafts on Clean.
  click(panel, s, st, 522, 165);
  click(panel, s, st, 1074, 165);
  CHECK(std::lround(s.get(P_LAST12)) == 0);
  const double c1d = s.get(P_CH1_GAIN), c2d = s.get(P_CH2_GAIN);
  drag(278, 717, 40);
  CHECK(s.get(P_CH1_GAIN) > c1d + 0.5);
  CHECK(std::fabs(s.get(P_CH2_GAIN) - c2d) < 1e-9);

  // Page tabs.
  click(panel, s, st, 220, 95);
  CHECK(st.page == 1);
  // Gate (NS-2 art): Boss knobs for Threshold/Decay and baked footswitch.
  {
    const double oldThresh = s.get(P_GATE_THRESH);
    drag(262, 327, 60);
    CHECK(s.get(P_GATE_THRESH) > oldThresh + 0.2);
    const double oldDecay = s.get(P_GATE_DECAY);
    drag(341, 327, -60);
    CHECK(s.get(P_GATE_DECAY) < oldDecay - 0.2);
    click(panel, s, st, 300, 730);
    CHECK(std::lround(s.get(P_GATE_ON)) == 1);
    click(panel, s, st, 300, 730);
    CHECK(std::lround(s.get(P_GATE_ON)) == 0);
  }
  // Compressor (CS-3 art): Level/Tone/Attack/Sustain knobs and baked switch.
  {
    const double oldLevel = s.get(P_COMP_OUTPUT);
    drag(682, 330, 60);
    CHECK(s.get(P_COMP_OUTPUT) > oldLevel + 0.2);
    const double oldTone = s.get(P_COMP_TONE);
    drag(760, 330, 60);
    CHECK(s.get(P_COMP_TONE) > oldTone + 0.2);
    const double oldAttack = s.get(P_COMP_ATTACK);
    drag(839, 330, 60);
    CHECK(s.get(P_COMP_ATTACK) > oldAttack + 0.2);
    const double oldSustain = s.get(P_COMP_RATIO);
    drag(917, 330, 60);
    CHECK(s.get(P_COMP_RATIO) > oldSustain + 0.2);
    click(panel, s, st, 800, 745);
    CHECK(std::lround(s.get(P_COMP_ON)) == 1);
    click(panel, s, st, 800, 745);
    CHECK(std::lround(s.get(P_COMP_ON)) == 0);
  }
  // TS808 art: live black TONE knob on its socket and baked footswitch target.
  {
    const double oldTone = s.get(P_DRIVE_TONE);
    drag(1304, 402, 60);
    CHECK(s.get(P_DRIVE_TONE) > oldTone + 0.2);
    click(panel, s, st, 1304, 770);
    CHECK(std::lround(s.get(P_DRIVE_ON)) == 1);
    click(panel, s, st, 1304, 770);
    CHECK(std::lround(s.get(P_DRIVE_ON)) == 0);
  }
  click(panel, s, st, 360, 95);
  CHECK(st.page == 2);

  // IR picker: click the Slot A name on the pedal screen, choose I Am Ready.
  click(panel, s, st, 700, 355);
  CHECK(st.irOpen);
  CHECK(st.irSlot == 0);
  click(panel, s, st, 600, 326); // row for I Am Ready (index 1)
  CHECK(!st.irOpen);
  CHECK(std::lround(s.get(P_CAB_A_IR)) == 1);

  // Clicking the Slot B screen row opens its browser and enables B.
  click(panel, s, st, 700, 382);
  CHECK(st.irOpen && st.irSlot == 1);
  click(panel, s, st, 600, 326);
  CHECK(std::lround(s.get(P_CAB_B_IR)) == 1);
  CHECK(std::lround(s.get(P_CAB_B_ON)) == 1);
  CHECK(!st.irOpen);

  // Time page: two Aleviate footswitches, six knobs and the utility strip.
  click(panel, s, st, 520, 95);
  CHECK(st.page == 3);
  // Tapping the baked LED lenses must not bypass the effects.
  click(panel, s, st, 614, 724); // Reverb LED
  click(panel, s, st, 986, 723); // Delay LED
  CHECK(std::lround(s.get(P_REVERB_ON)) == 0);
  CHECK(std::lround(s.get(P_DELAY_ON)) == 0);
  click(panel, s, st, 987, 822); // Delay footswitch below the LED
  CHECK(std::lround(s.get(P_DELAY_ON)) == 1);
  click(panel, s, st, 617, 822); // Reverb footswitch below the LED
  CHECK(std::lround(s.get(P_REVERB_ON)) == 1);
  const double oldDry = s.get(P_DELAY_DRY);
  drag(1059, 423, -60); // Dry knob
  CHECK(s.get(P_DELAY_DRY) < oldDry - 0.2);
  const double oldWet = s.get(P_DELAY_MIX);
  drag(888, 421, 60); // Wet knob
  CHECK(s.get(P_DELAY_MIX) > oldWet + 0.2);
  const double oldFeedback = s.get(P_DELAY_FEEDBACK);
  drag(701, 337, 60); // Feedback knob
  CHECK(s.get(P_DELAY_FEEDBACK) > oldFeedback + 0.2);
  const double oldTime = s.get(P_DELAY_TIME);
  drag(702, 504, -60); // Time knob
  CHECK(s.get(P_DELAY_TIME) < oldTime - 0.2);
  const double oldReverb = s.get(P_REVERB_MIX);
  drag(530, 334, 60); // Reverb knob
  CHECK(s.get(P_REVERB_MIX) > oldReverb + 0.2);
  const double oldDecay = s.get(P_REVERB_DECAY);
  drag(531, 505, -60); // Decay knob
  CHECK(s.get(P_REVERB_DECAY) < oldDecay - 0.2);
  click(panel, s, st, 780, 161);   // DELAY SYNC pill
  CHECK(std::lround(s.get(P_DELAY_SYNC)) == 1);
  click(panel, s, st, 1010, 161);  // 1/8. division (index 2)
  CHECK(std::lround(s.get(P_DELAY_DIV)) == 2);
  click(panel, s, st, 1395, 161);  // REVERB TRAIL
  CHECK(std::lround(s.get(P_REVERB_TRAIL)) == 1);

  // Drop import: copies into the per-user folder, bumps the revision and
  // selects the new user IR.
  {
    char tmpl[] = "/tmp/s5153-panel-XXXXXX";
    char* dir = mkdtemp(tmpl);
    CHECK(dir != nullptr);
    if (dir) {
      setenv("XDG_DATA_HOME", dir, 1);
      st.page = 2;
      st.irSlot = 0;
      const std::string wav = assets + "/irs/tk/I Am Ready.wav";
      const int before = static_cast<int>(std::lround(s.get(P_CAB_A_IR)));
      CHECK(panel.importDroppedFile(s, st, wav));
      const int after = static_cast<int>(std::lround(s.get(P_CAB_A_IR)));
      CHECK(after > before);
      CHECK(after >= 36);
      CHECK(st.notice.find("Imported") == 0);
      std::filesystem::remove_all(dir);
    }
  }

  if (failures) {
    std::fprintf(stderr, "%d panel failures\n", failures);
    return 1;
  }
  std::printf("s5153 panel interaction tests passed\n");
  return 0;
}
