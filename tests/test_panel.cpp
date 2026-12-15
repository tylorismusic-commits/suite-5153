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

  // Channel tabs and return-to-last-1/2 logic.
  CHECK(std::lround(s.get(P_CHANNEL)) == 2);
  CHECK(std::lround(st.last12) == 0);
  click(panel, s, st, 800, 165);   // CH 2 Crunch
  CHECK(std::lround(s.get(P_CHANNEL)) == 1);
  CHECK(st.last12 == 1);
  click(panel, s, st, 1074, 165);  // CH 3 Lead
  CHECK(std::lround(s.get(P_CHANNEL)) == 2);
  CHECK(st.last12 == 1);
  // Paper face select buttons: 1/2 returns to last 1/2, then toggles.
  click(panel, s, st, 735, 717);   // ONE / TWO
  CHECK(std::lround(s.get(P_CHANNEL)) == 1);
  click(panel, s, st, 1248, 717);  // THREE
  CHECK(std::lround(s.get(P_CHANNEL)) == 2);
  click(panel, s, st, 735, 717);
  CHECK(std::lround(s.get(P_CHANNEL)) == 1);
  click(panel, s, st, 735, 717);
  CHECK(std::lround(s.get(P_CHANNEL)) == 0);

  // Face knob drag.
  const double oldGain = s.get(P_CH3_GAIN);
  panel.pointerDown(s, st, 794, 717, false);
  panel.pointerMove(s, st, 794, 657, false);
  panel.pointerUp();
  CHECK(s.get(P_CH3_GAIN) > oldGain + 1.5);
  CHECK(st.activeParam == P_CH3_GAIN);

  // Dual concentric: inner hit edits Ch 1, outer hit edits Ch 2.
  const double c1 = s.get(P_CH1_GAIN);
  panel.pointerDown(s, st, 278, 717, false);
  panel.pointerMove(s, st, 278, 687, false);
  panel.pointerUp();
  CHECK(s.get(P_CH1_GAIN) > c1);
  const double c2 = s.get(P_CH2_GAIN);
  panel.pointerDown(s, st, 296, 717, false);
  panel.pointerMove(s, st, 296, 687, false);
  panel.pointerUp();
  CHECK(s.get(P_CH2_GAIN) > c2);

  // Page tabs.
  click(panel, s, st, 220, 95);
  CHECK(st.page == 1);
  click(panel, s, st, 360, 95);
  CHECK(st.page == 2);

  // IR picker: select I Am Ready into slot A.
  click(panel, s, st, 600, 288);
  CHECK(st.irOpen);
  click(panel, s, st, 600, 326); // row for I Am Ready (index 1)
  CHECK(!st.irOpen);
  CHECK(std::lround(s.get(P_CAB_A_IR)) == 1);

  // Selecting slot B via picker enables B.
  click(panel, s, st, 1360, 288); // SELECT IR in slot B
  CHECK(st.irOpen && st.irSlot == 1);
  click(panel, s, st, 600, 326);
  CHECK(std::lround(s.get(P_CAB_B_IR)) == 1);
  CHECK(std::lround(s.get(P_CAB_B_ON)) == 1);
  CHECK(!st.irOpen);

  // Time page and bypass toggles.
  click(panel, s, st, 520, 95);
  CHECK(st.page == 3);
  click(panel, s, st, 483, 344); // Delay Digital mode
  CHECK(std::lround(s.get(P_DELAY_MODE)) == 2);
  click(panel, s, st, 1610, 267); // outside; ignored
  click(panel, s, st, 665, 267);  // Delay ON
  CHECK(std::lround(s.get(P_DELAY_ON)) == 1);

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
