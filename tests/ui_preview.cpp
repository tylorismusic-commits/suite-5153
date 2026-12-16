// Suite 5153 — offline UI preview
// SPDX-License-Identifier: GPL-3.0-or-later
#include <cairo.h>

#include <cstdio>
#include <filesystem>
#include <string>

#include "params.hpp"
#include "ui/panel.hpp"

int main(int argc, char** argv) {
  const std::string assets = argc > 1 ? argv[1] : "assets";
  const std::string outDir = argc > 2 ? argv[2] : "docs";
  std::filesystem::create_directories(outDir);

  s5153::Shared shared;
  shared.inPeakLDb.store(-18.0f);
  shared.inPeakRDb.store(-20.0f);
  shared.outPeakLDb.store(-12.0f);
  shared.outPeakRDb.store(-14.0f);

  s5153::Panel panel;
  panel.loadFont(assets);

  const char* names[4] = {"amp", "pedals", "cab", "time"};
  for (int page = 0; page < 4; ++page) {
    s5153::PanelState state;
    state.page = page;
    panel.tick(shared, state);
    cairo_surface_t* surface =
        cairo_image_surface_create(CAIRO_FORMAT_ARGB32, s5153::kPanelWidth, s5153::kPanelHeight);
    cairo_t* cr = cairo_create(surface);
    panel.draw(cr, shared, state);
    cairo_destroy(cr);
    const std::string path = outDir + "/suite-5153-" + names[page] + ".png";
    const cairo_status_t st = cairo_surface_write_to_png(surface, path.c_str());
    cairo_surface_destroy(surface);
    if (st != CAIRO_STATUS_SUCCESS) {
      std::fprintf(stderr, "failed to write %s\n", path.c_str());
      return 1;
    }
    std::printf("wrote %s\n", path.c_str());
  }

  // Channel 1 and the cab picker are useful visual regression states.
  {
    shared.set(s5153::P_CHANNEL, 0);
    s5153::PanelState state;
    state.page = 0;
    panel.tick(shared, state);
    cairo_surface_t* surface =
        cairo_image_surface_create(CAIRO_FORMAT_ARGB32, s5153::kPanelWidth, s5153::kPanelHeight);
    cairo_t* cr = cairo_create(surface);
    panel.draw(cr, shared, state);
    cairo_destroy(cr);
    cairo_surface_write_to_png(surface, (outDir + "/suite-5153-amp-clean.png").c_str());
    cairo_surface_destroy(surface);
  }
  {
    shared.set(s5153::P_CHANNEL, 2);
    s5153::PanelState state;
    state.page = 2;
    state.irOpen = true;
    state.irSlot = 0;
    panel.tick(shared, state);
    cairo_surface_t* surface =
        cairo_image_surface_create(CAIRO_FORMAT_ARGB32, s5153::kPanelWidth, s5153::kPanelHeight);
    cairo_t* cr = cairo_create(surface);
    panel.draw(cr, shared, state);
    cairo_destroy(cr);
    cairo_surface_write_to_png(surface, (outDir + "/suite-5153-ir-picker.png").c_str());
    cairo_surface_destroy(surface);
  }
  {
    // BPM-synced delay + Reverb Trail enabled, with a host tempo present.
    shared.set(s5153::P_DELAY_SYNC, 1);
    shared.set(s5153::P_DELAY_DIV, 2);
    shared.set(s5153::P_REVERB_TRAIL, 1);
    shared.hostBpm.store(120.0f, std::memory_order_relaxed);
    shared.hostTempo.store(true, std::memory_order_relaxed);
    s5153::PanelState state;
    state.page = 3;
    panel.tick(shared, state);
    cairo_surface_t* surface =
        cairo_image_surface_create(CAIRO_FORMAT_ARGB32, s5153::kPanelWidth, s5153::kPanelHeight);
    cairo_t* cr = cairo_create(surface);
    panel.draw(cr, shared, state);
    cairo_destroy(cr);
    cairo_surface_write_to_png(surface, (outDir + "/suite-5153-time-sync.png").c_str());
    cairo_surface_destroy(surface);
  }
  return 0;
}
