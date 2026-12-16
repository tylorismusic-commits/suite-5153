// Suite 5153 — Cairo editor panel
// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/panel.hpp"

#include <cairo-ft.h>
#include <ft2build.h>
#include FT_FREETYPE_H

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <utility>

#include "value_text.hpp"

namespace s5153 {
namespace {

constexpr double kPi = 3.14159265358979323846;

struct Col { double r, g, b; };
constexpr Col kBg{0.047, 0.055, 0.067};
constexpr Col kPanel{0.078, 0.092, 0.110};
constexpr Col kPanel2{0.105, 0.123, 0.146};
constexpr Col kLine{0.180, 0.205, 0.240};
constexpr Col kLine2{0.270, 0.305, 0.355};
constexpr Col kText{0.945, 0.925, 0.885};
constexpr Col kDim{0.560, 0.600, 0.645};
constexpr Col kDim2{0.350, 0.390, 0.435};
constexpr Col kMint{0.388, 0.839, 0.706};
constexpr Col kAmber{0.880, 0.655, 0.365};
constexpr Col kGreen{0.360, 0.840, 0.540};
constexpr Col kBlue{0.350, 0.620, 0.960};
constexpr Col kRed{0.960, 0.330, 0.330};
constexpr Col kGold{0.800, 0.690, 0.440};

double clamp01d(double v) { return std::min(1.0, std::max(0.0, v)); }

cairo_surface_t* resizeSurface(cairo_surface_t* src, int w, int h) {
  if (!src || w <= 0 || h <= 0) return nullptr;
  cairo_surface_t* dst = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h);
  if (cairo_surface_status(dst) != CAIRO_STATUS_SUCCESS) {
    cairo_surface_destroy(dst);
    return nullptr;
  }
  cairo_t* cr = cairo_create(dst);
  const int sw = cairo_image_surface_get_width(src);
  const int sh = cairo_image_surface_get_height(src);
  cairo_scale(cr, static_cast<double>(w) / sw, static_cast<double>(h) / sh);
  cairo_set_source_surface(cr, src, 0, 0);
  cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_BEST);
  cairo_paint(cr);
  cairo_destroy(cr);
  return dst;
}

double normValue(const Shared& s, uint32_t p) {
  const ParamSpec& spec = kParamSpecs[p];
  const double span = spec.max - spec.min;
  if (span <= 0.0) return 0.0;
  return clamp01d((s.get(p) - spec.min) / span);
}

Col channelColor(int ch) {
  return ch == 0 ? kGreen : (ch == 1 ? kBlue : kRed);
}

const char* channelName(int ch) {
  return ch == 0 ? "CLEAN" : (ch == 1 ? "CRUNCH" : "LEAD");
}

// TS808 body crop and display mapping: source crop (110,250)-(720,1220),
// displayed at (1090,220) with height 680 px.
constexpr double kTs808X = 1090.0;
constexpr double kTs808Y = 220.0;
constexpr double kTs808Scale = 680.0 / 970.0;
double ts808X(double sourceX) { return kTs808X + (sourceX - 110.0) * kTs808Scale; }
double ts808Y(double sourceY) { return kTs808Y + (sourceY - 250.0) * kTs808Scale; }

// Compressor body crop (224,4)-(800,1022), displayed at (608,220) 385x680.
constexpr double kCompX = 608.0, kCompY = 220.0, kCompScale = 680.0 / 1018.0;
double compX(double sourceX) { return kCompX + (sourceX - 224.0) * kCompScale; }
double compY(double sourceY) { return kCompY + (sourceY - 4.0) * kCompScale; }

// Gate body crop (471,51)-(838,686), displayed at (104,220) 393x680.
constexpr double kGateX = 104.0, kGateY = 220.0, kGateScale = 680.0 / 635.0;
double gateX(double sourceX) { return kGateX + (sourceX - 471.0) * kGateScale; }
double gateY(double sourceY) { return kGateY + (sourceY - 51.0) * kGateScale; }

// Aleviate body crop (44,165)-(979,859), displayed at (331,214) 938x696.
constexpr double kAleviateX = 331.0, kAleviateY = 214.0;
constexpr double kAleviateScale = 696.0 / 694.0;
double alevX(double sourceX) { return kAleviateX + (sourceX - 44.0) * kAleviateScale; }
double alevY(double sourceY) { return kAleviateY + (sourceY - 165.0) * kAleviateScale; }

// Draw a live red pedal jewel over a baked lens.
void drawRedJewel(cairo_t* cr, double cx, double cy, double coverR,
                  double lensR, double glowR, bool on) {
  cairo_new_path(cr);
  cairo_set_source_rgb(cr, 0.030, 0.036, 0.042);
  cairo_arc(cr, cx, cy, coverR, 0, 2 * kPi);
  cairo_fill(cr);
  if (on) {
    cairo_new_path(cr);
    cairo_set_source_rgba(cr, kRed.r, kRed.g, kRed.b, 0.22);
    cairo_arc(cr, cx, cy, glowR, 0, 2 * kPi);
    cairo_fill(cr);
    cairo_pattern_t* g = cairo_pattern_create_radial(
        cx - lensR * 0.30, cy - lensR * 0.34, lensR * 0.06, cx, cy, lensR);
    cairo_pattern_add_color_stop_rgb(g, 0.0, 1.0, 0.78, 0.72);
    cairo_pattern_add_color_stop_rgb(g, 0.30, 0.98, 0.25, 0.23);
    cairo_pattern_add_color_stop_rgb(g, 0.75, 0.62, 0.05, 0.06);
    cairo_pattern_add_color_stop_rgb(g, 1.0, 0.21, 0.015, 0.02);
    cairo_new_path(cr);
    cairo_arc(cr, cx, cy, lensR, 0, 2 * kPi);
    cairo_set_source(cr, g);
    cairo_fill(cr);
    cairo_pattern_destroy(g);
    cairo_set_source_rgba(cr, 1.0, 0.88, 0.84, 0.84);
    cairo_arc(cr, cx - lensR * 0.30, cy - lensR * 0.35, lensR * 0.19, 0, 2 * kPi);
    cairo_fill(cr);
  } else {
    cairo_set_source_rgb(cr, 0.12, 0.030, 0.035);
    cairo_arc(cr, cx, cy, lensR, 0, 2 * kPi);
    cairo_fill(cr);
  }
  cairo_new_path(cr);
  cairo_set_source_rgba(cr, 0.72, 0.75, 0.78, 0.55);
  cairo_set_line_width(cr, 1.2);
  cairo_arc(cr, cx, cy, lensR + 0.4, 0, 2 * kPi);
  cairo_stroke(cr);
}

// Tint a supplied clear-lens pedal LED when its effect is engaged.  The
// baked bezel and dome stay visible underneath the translucent glow.
void drawAleviateLight(cairo_t* cr, double cx, double cy, double r, bool on) {
  if (!on) return;
  cairo_save(cr);
  cairo_pattern_t* halo = cairo_pattern_create_radial(
      cx, cy, r * 0.70, cx, cy, r * 2.8);
  cairo_pattern_add_color_stop_rgba(halo, 0.0, 1.0, 0.30, 0.20, 0.46);
  cairo_pattern_add_color_stop_rgba(halo, 0.40, 1.0, 0.20, 0.12, 0.22);
  cairo_pattern_add_color_stop_rgba(halo, 1.0, 1.0, 0.12, 0.08, 0.0);
  cairo_new_path(cr);
  cairo_arc(cr, cx, cy, r * 2.8, 0, 2 * kPi);
  cairo_set_source(cr, halo);
  cairo_fill(cr);
  cairo_pattern_destroy(halo);

  cairo_new_path(cr);
  cairo_arc(cr, cx, cy, r, 0, 2 * kPi);
  cairo_clip(cr);
  cairo_pattern_t* lens = cairo_pattern_create_radial(
      cx - r * 0.28, cy - r * 0.32, r * 0.08, cx, cy, r * 1.08);
  cairo_pattern_add_color_stop_rgba(lens, 0.0, 1.0, 0.90, 0.80, 0.95);
  cairo_pattern_add_color_stop_rgba(lens, 0.24, 1.0, 0.46, 0.34, 0.94);
  cairo_pattern_add_color_stop_rgba(lens, 0.66, 0.94, 0.12, 0.11, 0.86);
  cairo_pattern_add_color_stop_rgba(lens, 1.0, 0.42, 0.02, 0.02, 0.72);
  cairo_new_path(cr);
  cairo_arc(cr, cx, cy, r, 0, 2 * kPi);
  cairo_set_source(cr, lens);
  cairo_fill(cr);
  cairo_pattern_destroy(lens);

  cairo_new_path(cr);
  cairo_set_source_rgba(cr, 1.0, 0.94, 0.90, 0.82);
  cairo_arc(cr, cx - r * 0.28, cy - r * 0.32, r * 0.22, 0, 2 * kPi);
  cairo_fill(cr);
  cairo_restore(cr);
}

constexpr double kDivBeats[4] = {1.0, 0.5, 0.75, 0.25};
const char* const kDivNames[4] = {"1/4", "1/8", "1/8.", "1/16"};

double currentBpm(const Shared& s) {
  double bpm = s.hostTempo.load(std::memory_order_relaxed)
                   ? static_cast<double>(s.hostBpm.load(std::memory_order_relaxed))
                   : s.get(P_BPM);
  if (!std::isfinite(bpm) || bpm < 20.0) bpm = 120.0;
  return std::clamp(bpm, 20.0, 400.0);
}

std::string ellipsize(const std::string& s, size_t maxLen) {
  if (s.size() <= maxLen) return s;
  return s.substr(0, maxLen > 1 ? maxLen - 1 : 0) + "…";
}

} // namespace

// ---------------------------------------------------------------------------
// Construction / resources
// ---------------------------------------------------------------------------

Panel::Panel() {
  fallbackFont_ = cairo_toy_font_face_create(
      "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
  font_ = fallbackFont_;
  cairo_font_face_reference(font_);
}

Panel::~Panel() {
  if (grain_) cairo_surface_destroy(grain_);
  if (bgSurf_) cairo_surface_destroy(bgSurf_);
  if (headSurf_) cairo_surface_destroy(headSurf_);
  if (knobSurf_) cairo_surface_destroy(knobSurf_);
  for (auto& kv : silverCache_) cairo_surface_destroy(kv.second);
  if (silverKnobSurf_) cairo_surface_destroy(silverKnobSurf_);
  if (pedalButtonSurf_) cairo_surface_destroy(pedalButtonSurf_);
  if (irPedalSurf_) cairo_surface_destroy(irPedalSurf_);
  if (font_ && font_ != fallbackFont_) cairo_font_face_destroy(font_);
  if (fallbackFont_) cairo_font_face_destroy(fallbackFont_);
  if (ftFace_) FT_Done_Face(static_cast<FT_Face>(ftFace_));
  if (ft_) FT_Done_FreeType(static_cast<FT_Library>(ft_));
}

void Panel::loadFont(const std::string& resourceDir) {
  resourceDir_ = resourceDir;
  if (!ft_ && !resourceDir_.empty()) {
    std::filesystem::path base = std::filesystem::path(resourceDir_);
    std::filesystem::path fontPath = base / "fonts" / "Jost-ExtraBold.ttf";
    FT_Library lib = nullptr;
    FT_Face face = nullptr;
    if (FT_Init_FreeType(&lib) == 0 &&
        FT_New_Face(lib, fontPath.string().c_str(), 0, &face) == 0) {
      cairo_font_face_t* font = cairo_ft_font_face_create_for_ft_face(face, 0);
      if (cairo_font_face_status(font) == CAIRO_STATUS_SUCCESS) {
        if (font_ && font_ != fallbackFont_) cairo_font_face_destroy(font_);
        ft_ = lib;
        ftFace_ = face;
        font_ = font;
      } else {
        cairo_font_face_destroy(font);
        FT_Done_Face(face);
        FT_Done_FreeType(lib);
      }
    } else if (lib) {
      FT_Done_FreeType(lib);
    }
    auto load = [&](const char* rel) -> cairo_surface_t* {
      std::filesystem::path p = base / rel;
      if (!std::filesystem::exists(p)) return nullptr;
      cairo_surface_t* s = cairo_image_surface_create_from_png(p.string().c_str());
      if (cairo_surface_status(s) != CAIRO_STATUS_SUCCESS) {
        cairo_surface_destroy(s);
        return nullptr;
      }
      return s;
    };
    auto replaceSurface = [&](cairo_surface_t*& slot, cairo_surface_t* raw,
                              int w, int h) {
      if (!raw) return;
      if (slot) cairo_surface_destroy(slot);
      slot = resizeSurface(raw, w, h);
      if (!slot) slot = raw;
      else cairo_surface_destroy(raw);
    };
    if (!headSurf_) replaceSurface(headSurf_, load("ui/amp/head.png"), 1400, 515);
    if (!knobSurf_) replaceSurface(knobSurf_, load("ui/amp/knob.png"), 87, 87);
    if (!silverKnobSurf_) silverKnobSurf_ = load("ui/controls/knob_silver.png");
    if (!pedalButtonSurf_) {
      replaceSurface(pedalButtonSurf_, load("ui/controls/pedal_button.png"), 74, 74);
    }
    if (!irPedalSurf_) replaceSurface(irPedalSurf_, load("ui/cab/ir_pedal.png"), 922, 691);
    if (!ts808BodySurf_) {
      replaceSurface(ts808BodySurf_, load("ui/pedals/ts808_body.png"), 428, 680);
    }
    if (!ts808KnobSurf_) ts808KnobSurf_ = load("ui/pedals/ts808_knob.png");
    if (!gateBodySurf_) replaceSurface(gateBodySurf_, load("ui/pedals/gate_body.png"), 393, 680);
    if (!compBodySurf_) replaceSurface(compBodySurf_, load("ui/pedals/compressor_body.png"), 385, 680);
    if (!bossKnobGateBodySurf_) {
      replaceSurface(bossKnobGateBodySurf_,
                     load("ui/pedals/boss_knob_body.png"), 66, 66);
    }
    if (!bossKnobGatePointerSurf_) {
      replaceSurface(bossKnobGatePointerSurf_,
                     load("ui/pedals/boss_knob_pointer.png"), 66, 66);
    }
    if (!bossKnobCompBodySurf_) {
      replaceSurface(bossKnobCompBodySurf_,
                     load("ui/pedals/boss_knob_body.png"), 70, 70);
    }
    if (!bossKnobCompPointerSurf_) {
      replaceSurface(bossKnobCompPointerSurf_,
                     load("ui/pedals/boss_knob_pointer.png"), 70, 70);
    }
    if (!aleviateBodySurf_) {
      replaceSurface(aleviateBodySurf_, load("ui/pedals/aleviate_body.png"), 938, 696);
    }
    if (!aleviateKnobSurf_) {
      replaceSurface(aleviateKnobSurf_, load("ui/pedals/aleviate_knob.png"), 68, 68);
    }
  }
  Shared dummy;
  scanLibrary(dummy);
}

void Panel::scanLibrary(const Shared& shared) {
  irs_ = scanIrLibrary(resourceDir_);
  seenIrRevision_ = shared.irRevision.load(std::memory_order_relaxed);
  scanned_ = true;
  irScrollMax_ = std::max(0, static_cast<int>(irs_.size()) - 14);
}

double Panel::nowSeconds() const {
  using namespace std::chrono;
  return duration<double>(steady_clock::now().time_since_epoch()).count();
}

// Cache the brushed-silver sprite at each display radius so drag frames only
// rotate a small bitmap instead of resampling the 256px source every time.
cairo_surface_t* Panel::scaledSilver(double r) const {
  if (!silverKnobSurf_) return nullptr;
  const int size = std::max(12, static_cast<int>(std::lround(2.0 * r * 1.035)));
  for (const auto& kv : silverCache_) {
    if (kv.first == size) return kv.second;
  }
  cairo_surface_t* scaled = resizeSurface(silverKnobSurf_, size, size);
  if (scaled) silverCache_.emplace_back(size, scaled);
  return scaled;
}

// The full-window radial ambient gradient is the most expensive single draw
// operation in the editor (~30 ms/frame on a software rasterizer). Bake it
// once and blit the cached surface each frame.
void Panel::ensureBackground() {
  if (bgSurf_) return;
  cairo_surface_t* s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, kPanelWidth,
                                                  kPanelHeight);
  if (cairo_surface_status(s) != CAIRO_STATUS_SUCCESS) {
    cairo_surface_destroy(s);
    return;
  }
  cairo_t* cr = cairo_create(s);
  cairo_set_source_rgb(cr, kBg.r, kBg.g, kBg.b);
  cairo_rectangle(cr, 0, 0, kPanelWidth, kPanelHeight);
  cairo_fill(cr);
  cairo_pattern_t* vg = cairo_pattern_create_radial(800, 430, 80, 800, 430, 980);
  cairo_pattern_add_color_stop_rgba(vg, 0.0, 0.12, 0.14, 0.17, 0.42);
  cairo_pattern_add_color_stop_rgba(vg, 1.0, 0.0, 0.0, 0.0, 0.0);
  cairo_set_source(cr, vg);
  cairo_rectangle(cr, 0, 72, kPanelWidth, kPanelHeight - 72);
  cairo_fill(cr);
  cairo_pattern_destroy(vg);
  cairo_destroy(cr);
  bgSurf_ = s;
}

// ---------------------------------------------------------------------------
// Text and drawing helpers
// ---------------------------------------------------------------------------

void Panel::roundRect(cairo_t* cr, double x, double y, double w, double h,
                      double r) const {
  const double d = kPi / 180.0;
  r = std::min(r, std::min(w, h) * 0.5);
  cairo_new_sub_path(cr);
  cairo_arc(cr, x + w - r, y + r, r, -90 * d, 0);
  cairo_arc(cr, x + w - r, y + h - r, r, 0, 90 * d);
  cairo_arc(cr, x + r, y + h - r, r, 90 * d, 180 * d);
  cairo_arc(cr, x + r, y + r, r, 180 * d, 270 * d);
  cairo_close_path(cr);
}

void Panel::fillRound(cairo_t* cr, double x, double y, double w, double h,
                      double r, double cr_, double cg, double cb, double a) const {
  roundRect(cr, x, y, w, h, r);
  cairo_set_source_rgba(cr, cr_, cg, cb, a);
  cairo_fill(cr);
}

void Panel::strokeRound(cairo_t* cr, double x, double y, double w, double h,
                        double r, double cr_, double cg, double cb, double a,
                        double width) const {
  roundRect(cr, x, y, w, h, r);
  cairo_set_source_rgba(cr, cr_, cg, cb, a);
  cairo_set_line_width(cr, width);
  cairo_stroke(cr);
}

void Panel::text(cairo_t* cr, const std::string& s, double x, double y,
                 double size, int align, double r, double g, double b,
                 bool display, bool bold) const {
  if (display && font_) {
    cairo_set_font_face(cr, font_);
  } else {
    cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL,
                           bold ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
  }
  cairo_set_font_size(cr, size);
  cairo_set_source_rgb(cr, r, g, b);
  cairo_text_extents_t e{};
  cairo_text_extents(cr, s.c_str(), &e);
  double tx = x;
  if (align == 1) tx = x - e.width * 0.5 - e.x_bearing;
  if (align == 2) tx = x - e.width - e.x_bearing;
  cairo_move_to(cr, tx, y);
  cairo_show_text(cr, s.c_str());
}

void Panel::textTracked(cairo_t* cr, const std::string& s, double x, double y,
                        double size, double tracking, int align, double r,
                        double g, double b, bool display) const {
  if (display && font_) cairo_set_font_face(cr, font_);
  else cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
  cairo_set_font_size(cr, size);
  cairo_set_source_rgb(cr, r, g, b);
  cairo_text_extents_t total{};
  cairo_text_extents(cr, s.c_str(), &total);
  double width = total.width + tracking * std::max<size_t>(0, s.size() - 1);
  double tx = x;
  if (align == 1) tx = x - width * 0.5;
  if (align == 2) tx = x - width;
  for (size_t i = 0; i < s.size();) {
    unsigned char lead = static_cast<unsigned char>(s[i]);
    size_t len = 1;
    if ((lead & 0xE0) == 0xC0) len = 2;
    else if ((lead & 0xF0) == 0xE0) len = 3;
    else if ((lead & 0xF8) == 0xF0) len = 4;
    if (i + len > s.size()) len = 1;
    std::string one = s.substr(i, len);
    cairo_text_extents_t e{};
    cairo_text_extents(cr, one.c_str(), &e);
    cairo_move_to(cr, tx, y);
    cairo_show_text(cr, one.c_str());
    tx += e.x_advance + tracking;
    i += len;
  }
}

void Panel::drawImage(cairo_t* cr, cairo_surface_t* surface, double x, double y,
                      double w, double h) const {
  if (!surface) return;
  const int iw = cairo_image_surface_get_width(surface);
  const int ih = cairo_image_surface_get_height(surface);
  if (iw <= 0 || ih <= 0) return;
  if (std::fabs(w - iw) < 0.01 && std::fabs(h - ih) < 0.01) {
    cairo_set_source_surface(cr, surface, x, y);
    cairo_paint(cr);
    return;
  }
  cairo_save(cr);
  cairo_translate(cr, x, y);
  cairo_scale(cr, w / iw, h / ih);
  cairo_set_source_surface(cr, surface, 0, 0);
  cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_BEST);
  cairo_paint(cr);
  cairo_restore(cr);
}

void Panel::drawRotatedSprite(cairo_t* cr, cairo_surface_t* surface, double cx,
                              double cy, double scale, double pivotX,
                              double pivotY, double angle) const {
  if (!surface) return;
  cairo_save(cr);
  cairo_translate(cr, cx, cy);
  cairo_rotate(cr, angle);
  cairo_scale(cr, scale, scale);
  cairo_set_source_surface(cr, surface, -pivotX, -pivotY);
  cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_BEST);
  cairo_paint(cr);
  cairo_restore(cr);
}

void Panel::drawMeter(cairo_t* cr, double x, double y, double w, double h,
                      float dbL, float dbR, const char* label) const {
  auto toNorm = [](float db) {
    const double dbc = std::clamp(static_cast<double>(db), -60.0, 0.0);
    return (dbc + 60.0) / 60.0;
  };
  (void)h;
  text(cr, label, x - 8, y + 15, 10, 2, kDim.r, kDim.g, kDim.b, false, true);
  for (int i = 0; i < 2; ++i) {
    const double yy = y + (i ? 14.0 : 0.0);
    fillRound(cr, x, yy, w, 7, 3.5, 0.15, 0.18, 0.21, 1.0);
    const double n = toNorm(i == 0 ? dbL : dbR);
    if (n > 0.005) {
      cairo_save(cr);
      roundRect(cr, x, yy, w, 7, 3.5);
      cairo_clip(cr);
      cairo_set_source_rgb(cr, kMint.r, kMint.g, kMint.b);
      cairo_rectangle(cr, x, yy, w * n, 7);
      cairo_fill(cr);
      cairo_restore(cr);
    }
  }
}

// ---------------------------------------------------------------------------
// Layout
// ---------------------------------------------------------------------------

void Panel::addKnob(uint32_t param, double x, double y, double r,
                    const char* label, int variant) {
  Widget w;
  w.kind = Kind::Knob;
  w.param = param;
  w.x = x;
  w.y = y;
  w.w = w.h = r * 2.0;
  w.r = r;
  w.label = label;
  w.variant = variant;
  widgets_.push_back(w);
}

void Panel::addToggle(uint32_t param, double x, double y, double w, double h,
                      const char* label, int variant) {
  Widget b;
  b.kind = Kind::Toggle;
  b.param = param;
  b.x = x;
  b.y = y;
  b.w = w;
  b.h = h;
  b.label = label;
  b.variant = variant;
  b.r = std::min(w, h) * 0.5;
  widgets_.push_back(b);
}

void Panel::addMode(uint32_t param, double x, double y, double w, double h,
                    const char* label, double value) {
  Widget b;
  b.kind = Kind::Mode;
  b.param = param;
  b.value = value;
  b.x = x;
  b.y = y;
  b.w = w;
  b.h = h;
  b.label = label;
  widgets_.push_back(b);
}

void Panel::addAction(double x, double y, double w, double h, const char* label,
                      int action, int index) {
  Widget b;
  b.kind = Kind::Action;
  b.variant = action;
  b.index = index;
  b.x = x;
  b.y = y;
  b.w = w;
  b.h = h;
  b.label = label;
  widgets_.push_back(b);
}

void Panel::layout(const Shared& shared, const PanelState& state) {
  widgets_.clear();

  // Header power + HQ.
  {
    Widget p;
    p.kind = Kind::Power;
    p.param = P_POWER;
    p.x = 1516;
    p.y = 18;
    p.w = 46;
    p.h = 46;
    p.r = 23;
    widgets_.push_back(p);
    addToggle(P_HQ, 1370, 22, 88, 28, "HQ 4x", 0);
  }

  // Page tabs.
  static const char* kTabNames[4] = {"AMP", "PEDALS", "CAB", "DELAY + REVERB"};
  static const double kTabX[4] = {38, 180, 336, 470};
  static const double kTabW[4] = {110, 130, 110, 210};
  for (int i = 0; i < 4; ++i) {
    Widget t;
    t.kind = Kind::PageTab;
    t.value = i;
    t.x = kTabX[i];
    t.y = 78;
    t.w = kTabW[i];
    t.h = 38;
    t.label = kTabNames[i];
    widgets_.push_back(t);
  }

  if (state.page == 0) {
    static const char* kCh[3] = {"CH 1  CLEAN", "CH 2  CRUNCH", "CH 3  LEAD"};
    for (int i = 0; i < 3; ++i) {
      Widget c;
      c.kind = Kind::ChannelTab;
      c.value = i;
      c.x = 396 + i * 274;
      c.y = 138;
      c.w = 260;
      c.h = 54;
      c.label = kCh[i];
      widgets_.push_back(c);
    }

    // Map source-sheet coordinates (full 1152x864 sheet) onto the 1600x1000
    // canvas: head crop origin (25,311), displayed at x=100 y=318, 1400x515.
    const double k = 1400.0 / 1102.0;
    auto sx = [&](double fullX) { return 100.0 + (fullX - 25.0) * k; };
    auto sy = [&](double fullY) { return 318.0 + (fullY - 311.0) * k; };
    auto faceKnob = [&](uint32_t param, double fullX, const char* label) {
      addKnob(param, sx(fullX), sy(625.0), 27, label, 0);
      widgets_.back().kind = Kind::FaceKnob;
      widgets_.back().h = 70;
    };

    // Ch 1 and Ch 2 share the same two physical shafts. The shaft's function
    // follows the active channel; while Ch 3 is selected, it stays attached
    // to whichever 1/2 channel was selected most recently.
    const int ch = std::clamp(
        static_cast<int>(std::lround(shared.get(P_CHANNEL))), 0, 2);
    const int ref = ch < 2 ? ch : std::clamp(
        static_cast<int>(std::lround(shared.get(P_LAST12))), 0, 1);
    faceKnob(ref == 0 ? P_CH1_GAIN : P_CH2_GAIN, 165.0, "GAIN");
    faceKnob(P_CH12_BASS, 243.0, "LOW");
    faceKnob(P_CH12_MID, 322.0, "MID");
    faceKnob(P_CH12_TREBLE, 399.0, "HIGH");
    faceKnob(ref == 0 ? P_CH1_VOLUME : P_CH2_VOLUME, 477.0, "VOLUME");
    faceKnob(P_CH3_GAIN, 571.0, "GAIN");
    faceKnob(P_CH3_BASS, 649.0, "LOW");
    faceKnob(P_CH3_MID, 726.0, "MID");
    faceKnob(P_CH3_TREBLE, 806.0, "HIGH");
    faceKnob(P_CH3_VOLUME, 883.0, "VOLUME");
    faceKnob(P_PRESENCE, 976.0, "PRESENCE");

    // The two physical SELECT switches sit above their paired LEDs on the
    // face plate, not at the knob shaft line.
    Widget w;
    w = Widget{};
    w.kind = Kind::ChannelButton;
    w.param = P_CHANNEL;
    w.value = 0;
    w.x = sx(524.8); w.y = sy(606.0); w.w = 28; w.h = 28; w.r = 14; w.label = "ONE / TWO";
    widgets_.push_back(w);
    w = Widget{};
    w.kind = Kind::ChannelButton;
    w.param = P_CHANNEL;
    w.value = 2;
    w.x = sx(929.5); w.y = sy(605.8); w.w = 28; w.h = 28; w.r = 14; w.label = "THREE";
    widgets_.push_back(w);

    addKnob(P_RESONANCE, 188, 900, 26, "RESONANCE", 2);
    addKnob(P_INPUT, 690, 900, 26, "INPUT", 2);
    addKnob(P_OUTPUT, 850, 900, 26, "OUTPUT", 2);
  } else if (state.page == 1) {
    auto artKnob = [&](uint32_t param, double x, double y, double r, int variant) {
      Widget k;
      k.kind = Kind::ArtKnob;
      k.param = param;
      k.x = x;
      k.y = y;
      k.r = r;
      k.w = k.h = r * 2.0;
      k.variant = variant;
      widgets_.push_back(k);
    };
    auto footTarget = [&](uint32_t param, double x, double y, double w, double h) {
      Widget f;
      f.kind = Kind::Toggle;
      f.param = param;
      f.variant = 8;
      f.x = x;
      f.y = y;
      f.w = w;
      f.h = h;
      widgets_.push_back(f);
    };

    // Gate: NS-2 body with two Boss knobs (Threshold, Decay) and the baked
    // metal footswitch as the bypass target. MODE is part of the art.
    artKnob(P_GATE_THRESH, gateX(618.95), gateY(151.0), 33.0, 1);
    artKnob(P_GATE_DECAY, gateX(692.6), gateY(151.0), 33.0, 1);
    footTarget(P_GATE_ON, gateX(511.0), gateY(432.0),
               gateX(802.0) - gateX(511.0), gateY(624.0) - gateY(432.0));

    // Compressor: CS-3 body with four Boss knobs (Level, Tone, Attack,
    // Sustain) and the baked black footswitch as the bypass target.
    artKnob(P_COMP_OUTPUT, compX(334.4), compY(168.0), 35.0, 2);
    artKnob(P_COMP_TONE, compX(452.0), compY(168.0), 35.0, 2);
    artKnob(P_COMP_ATTACK, compX(569.9), compY(168.0), 35.0, 2);
    artKnob(P_COMP_RATIO, compX(687.1), compY(168.0), 35.0, 2);
    footTarget(P_COMP_ON, compX(276.0), compY(612.0),
               compX(750.0) - compX(276.0), compY(969.0) - compY(612.0));

    // 808: the green TS808 pedal art with live black knobs on its sockets.
    // Socket centres fitted to the 11-dot rings around each shaft.
    artKnob(P_DRIVE_DRIVE, ts808X(267.7), ts808Y(395.8), 44.0, 0);
    artKnob(P_DRIVE_TONE, ts808X(415.65), ts808Y(508.9), 44.0, 0);
    artKnob(P_DRIVE_LEVEL, ts808X(560.8), ts808Y(394.9), 44.0, 0);
    footTarget(P_DRIVE_ON, ts808X(414.0) - 75.0, ts808Y(1035.0) - 62.0,
               150.0, 124.0);
  } else if (state.page == 2) {
    // IR-loader pedal. Inner screen is mapped from source (345..804, 182..246)
    // at the image placement used by drawCabPage.
    const double screenX = 621.0, screenY = 345.6, screenW = 367.2, rowH = 25.6;
    (void)screenW;
    for (int s = 0; s < 2; ++s) {
      Widget b;
      b.kind = Kind::IrSelect;
      b.param = s == 0 ? P_CAB_A_IR : P_CAB_B_IR;
      b.variant = 1; // transparent screen-row target; text is drawn by drawCabPage
      b.x = screenX;
      b.y = screenY + s * rowH;
      b.w = screenW;
      b.h = rowH;
      b.label = s == 0 ? "SLOT A NAME" : "SLOT B NAME";
      widgets_.push_back(b);
    }
    // Four cab knobs sit on the pedal body below the display.
    addKnob(P_CAB_A_LEVEL, 506, 520, 36, "LEVEL A");
    addKnob(P_CAB_A_PAN, 706, 520, 36, "PAN A");
    addKnob(P_CAB_B_LEVEL, 906, 520, 36, "LEVEL B");
    addKnob(P_CAB_B_PAN, 1106, 520, 36, "PAN B");
    // Blend/alignment/polarity pills and one bypass footswitch for each cab.
    addToggle(P_CAB_A_PHASE, 538, 632, 168, 34, "PHASE A", 0);
    addToggle(P_CAB_B_PHASE, 722, 632, 168, 34, "PHASE B", 0);
    addToggle(P_CAB_ALIGN, 906, 632, 190, 34, "AUTO-ALIGN", 0);
    addToggle(P_CAB_ON, 606, 690, 68, 68, "CAB A", 1);
    addToggle(P_CAB_B_ON, 938, 690, 68, 68, "CAB B", 1);
  } else {
    // Aleviate reverb + delay pedal: the supplied body art with six live
    // knobs and two round pedal-button bypass switches.
    auto artKnob = [&](uint32_t param, double x, double y, double r, int variant) {
      Widget k;
      k.kind = Kind::ArtKnob;
      k.param = param;
      k.x = x;
      k.y = y;
      k.r = r;
      k.w = k.h = r * 2.0;
      k.variant = variant;
      widgets_.push_back(k);
    };
    artKnob(P_REVERB_MIX, alevX(242.75), alevY(285.0), 34.0, 3);
    artKnob(P_DELAY_FEEDBACK, alevX(413.35), alevY(288.0), 34.0, 3);
    artKnob(P_DELAY_MIX, alevX(599.85), alevY(371.0), 34.0, 3);
    artKnob(P_DELAY_DRY, alevX(770.05), alevY(373.0), 34.0, 3);
    artKnob(P_REVERB_DECAY, alevX(243.15), alevY(455.0), 34.0, 3);
    artKnob(P_DELAY_TIME, alevX(413.8), alevY(454.0), 34.0, 3);
    // Footswitches sit in the lower body panel, below the baked REVERB and
    // DELAY LED lenses so the lights stay visible and live.
    addToggle(P_REVERB_ON, alevX(326.5) - 37.0, alevY(771.0) - 37.0,
              74.0, 74.0, "", 1);
    addToggle(P_DELAY_ON, alevX(697.0) - 37.0, alevY(771.0) - 37.0,
              74.0, 74.0, "", 1);
    // Host-visible utility strip above the pedal: Delay Sync, musical
    // divisions, manual BPM fallback, and the separate Reverb Trail control.
    addToggle(P_DELAY_SYNC, 700, 144, 160, 34, "DELAY SYNC", 0);
    for (int i = 0; i < 4; ++i) {
      addMode(P_DELAY_DIV, 872 + i * 56, 146, 52, 30, kDivNames[i], i);
    }
    addKnob(P_BPM, 1150, 166, 18, "BPM");
    addToggle(P_REVERB_TRAIL, 1300, 144, 190, 34, "REVERB TRAIL", 0);
  }

  if (state.irOpen) {
    addAction(1208, 166, 112, 34, "CLOSE", 0, 0);
    widgets_.back().kind = Kind::Close;
    const int maxScroll = std::max(0, static_cast<int>(irs_.size()) - 14);
    const int scroll = std::clamp(state.irScroll, 0, maxScroll);
    for (int i = 0; i < 14; ++i) {
      const int idx = scroll + i;
      if (idx >= static_cast<int>(irs_.size())) break;
      Widget row;
      row.kind = Kind::IrRow;
      row.index = idx;
      row.x = 282;
      row.y = 274 + i * 36;
      row.w = 1036;
      row.h = 34;
      row.text = irs_[static_cast<size_t>(idx)].name;
      widgets_.push_back(row);
    }
  }
}

// ---------------------------------------------------------------------------
// Interaction
// ---------------------------------------------------------------------------

bool Panel::hit(const Widget& w, double x, double y, uint32_t* chosenParam) const {
  const double dx = x - w.x;
  const double dy = y - w.y;
  if (w.kind == Kind::Knob || w.kind == Kind::ArtKnob || w.kind == Kind::FaceKnob) {
    if (dx * dx + dy * dy <= (w.r * 1.28) * (w.r * 1.28)) {
      if (chosenParam) *chosenParam = w.param;
      return true;
    }
    return false;
  }
  if (w.kind == Kind::FaceDual) {
    const double d2 = dx * dx + dy * dy;
    if (d2 <= (w.r * 0.50) * (w.r * 0.50)) {
      if (chosenParam) *chosenParam = w.param2;
      return true;
    }
    if (d2 <= (w.r * 1.28) * (w.r * 1.28)) {
      if (chosenParam) *chosenParam = w.param;
      return true;
    }
    return false;
  }
  if (w.kind == Kind::ChannelButton) {
    const double r = w.w * 0.5 + 5.0;
    return dx * dx + dy * dy <= r * r;
  }
  return x >= w.x && x <= w.x + w.w && y >= w.y && y <= w.y + w.h;
}

void Panel::beginDrag(const Widget& w, uint32_t param, double x, double y,
                      bool fine) {
  (void)w;
  dragParam_ = param;
  dragStartY_ = y;
  dragLastY_ = y;
  dragStartValue_ = 0.0;
  dragValue_ = 0.0;
  dragMoved_ = false;
  dragDeadzone_ = 2.0;
  dragMin_ = kParamSpecs[param].min;
  dragMax_ = kParamSpecs[param].max;
  dragFine_ = fine;
  lastMotionX_ = x;
}

void Panel::applyIrToSlot(Shared& shared, PanelState& state, int index) {
  if (index < 0 || index >= static_cast<int>(irs_.size())) return;
  const uint32_t param = state.irSlot == 1 ? P_CAB_B_IR : P_CAB_A_IR;
  shared.set(param, index);
  if (state.irSlot == 1) shared.set(P_CAB_B_ON, 1);
  state.irOpen = false;
  state.irHover = -1;
  state.notice = "Loaded " + irs_[static_cast<size_t>(index)].name;
  state.noticeUntil = nowSeconds() + 2.5;
}

void Panel::activate(Shared& shared, PanelState& state, const Widget& w,
                     double x, double y) {
  const double now = nowSeconds();
  auto mark = [&](uint32_t p) {
    state.activeParam = p;
    state.activeUntil = now + 1.5;
  };
  if (w.kind == Kind::PageTab) {
    state.page = std::clamp(static_cast<int>(std::lround(w.value)), 0, 3);
    state.irOpen = false;
    return;
  }
  if (w.kind == Kind::ChannelTab || w.kind == Kind::ChannelButton) {
    const int cur = std::clamp(static_cast<int>(std::lround(shared.get(P_CHANNEL))), 0, 2);
    int last12 = std::clamp(static_cast<int>(std::lround(shared.get(P_LAST12))), 0, 1);
    int target = static_cast<int>(std::lround(w.value));
    if (w.kind == Kind::ChannelButton && target == 0) {
      target = cur == 2 ? last12 : (cur == 0 ? 1 : 0);
    }
    if (target < 2) {
      last12 = target;
    } else if (cur < 2) {
      // Selecting Ch 3 remembers the 1/2 channel the shared shafts stay on.
      last12 = cur;
    }
    state.last12 = last12;
    shared.set(P_LAST12, last12);
    shared.set(P_CHANNEL, target);
    mark(P_CHANNEL);
    return;
  }
  if (w.kind == Kind::Toggle || w.kind == Kind::Power) {
    shared.set(w.param, shared.get(w.param) > 0.5 ? 0.0 : 1.0);
    mark(w.param);
    return;
  }
  if (w.kind == Kind::Mode) {
    shared.set(w.param, w.value);
    mark(w.param);
    return;
  }
  if (w.kind == Kind::IrSelect) {
    state.irSlot = w.param == P_CAB_B_IR ? 1 : 0;
    state.irOpen = true;
    state.irHover = -1;
    const int sel = static_cast<int>(std::lround(shared.get(w.param)));
    state.irScroll = std::clamp(sel - 6, 0,
                                std::max(0, static_cast<int>(irs_.size()) - 14));
    return;
  }
  if (w.kind == Kind::Close) {
    state.irOpen = false;
    state.irHover = -1;
    return;
  }
  if (w.kind == Kind::IrRow) {
    applyIrToSlot(shared, state, w.index);
    return;
  }
  if (w.kind == Kind::Knob || w.kind == Kind::ArtKnob ||
      w.kind == Kind::FaceKnob || w.kind == Kind::FaceDual) {
    uint32_t param = w.param;
    if (w.kind == Kind::FaceDual) {
      const double dx = x - w.x;
      const double dy = y - w.y;
      if (dx * dx + dy * dy <= (w.r * 0.50) * (w.r * 0.50)) param = w.param2;
    }
    if (state.lastClickParam == param && now - state.lastClickTime < 0.34) {
      shared.set(param, kParamSpecs[param].def);
      state.lastClickParam = 0xffffffffu;
      state.activeParam = param;
      state.activeUntil = now + 1.5;
      dragParam_ = 0xffffffffu;
      return;
    }
    state.lastClickParam = param;
    state.lastClickTime = now;
    beginDrag(w, param, x, y, false);
    dragStartValue_ = shared.get(param);
    dragValue_ = dragStartValue_;
    state.activeParam = param;
    state.activeUntil = now + 1.5;
    return;
  }
}

bool Panel::pointerDown(Shared& shared, PanelState& state, double x, double y,
                        bool fine) {
  layout(shared, state);
  if (state.irOpen) {
    for (size_t i = widgets_.size(); i-- > 0;) {
      const Widget& w = widgets_[i];
      if ((w.kind == Kind::IrRow || w.kind == Kind::Close) && hit(w, x, y)) {
        activate(shared, state, w, x, y);
        return true;
      }
    }
    // Swallow clicks outside the picker panel, but close when clicking the
    // dimmed area.
    if (x < 250 || x > 1350 || y < 150 || y > 870) state.irOpen = false;
    return true;
  }
  for (size_t i = widgets_.size(); i-- > 0;) {
    const Widget& w = widgets_[i];
    uint32_t chosen = 0;
    if (hit(w, x, y, &chosen)) {
      // Fine drag is chosen by the Shift modifier at press time.
      activate(shared, state, w, x, y);
      if (dragParam_ != 0xffffffffu) {
        dragFine_ = fine;
      }
      return true;
    }
  }
  return false;
}

bool Panel::pointerMove(Shared& shared, PanelState& state, double x, double y,
                        bool fine) {
  if (state.irOpen) {
    state.irHover = -1;
    for (const auto& w : widgets_) {
      if (w.kind == Kind::IrRow && hit(w, x, y)) {
        state.irHover = w.index;
        break;
      }
    }
    return true;
  }
  if (dragParam_ == 0xffffffffu) return false;
  double stepPx = dragLastY_ - y;
  if (!dragMoved_) {
    // Swallow tiny click jitter so a plain click or right-click never nudges
    // the value, and require 2 px of motion before tracking starts.
    const double raw = dragStartY_ - y;
    if (std::fabs(raw) <= dragDeadzone_) {
      state.activeParam = dragParam_;
      state.activeUntil = nowSeconds() + 1.5;
      return true;
    }
    stepPx = raw - (raw > 0.0 ? dragDeadzone_ : -dragDeadzone_);
    dragMoved_ = true;
    // A real drag must not arm the double-click reset.
    state.lastClickParam = 0xffffffffu;
  }
  dragLastY_ = y;
  const double span = dragMax_ - dragMin_;
  // Fine (Shift) changes only subsequent motion, so value never jumps when
  // Shift is pressed or released mid-drag.
  const double sensitivity = (dragFine_ || fine ? 0.18 : 1.0) / 240.0;
  dragValue_ = std::clamp(dragValue_ + stepPx * span * sensitivity,
                          dragMin_, dragMax_);
  shared.set(dragParam_, dragValue_);
  state.activeParam = dragParam_;
  state.activeUntil = nowSeconds() + 1.5;
  return true;
}

void Panel::pointerUp() {
  dragParam_ = 0xffffffffu;
  dragMoved_ = false;
}

bool Panel::wheel(Shared& shared, PanelState& state, double x, double y,
                  double dy) {
  layout(shared, state);
  if (state.irOpen) {
    state.irScroll = std::clamp(state.irScroll - (dy > 0.0 ? 1 : -1), 0,
                                std::max(0, static_cast<int>(irs_.size()) - 14));
    return true;
  }
  for (size_t i = widgets_.size(); i-- > 0;) {
    const Widget& w = widgets_[i];
    uint32_t chosen = 0;
    if (hit(w, x, y, &chosen)) {
      if (w.kind == Kind::Knob || w.kind == Kind::ArtKnob ||
          w.kind == Kind::FaceKnob || w.kind == Kind::FaceDual) {
        const ParamSpec& s = kParamSpecs[chosen];
        const double step = (s.max - s.min) * 0.025;
        shared.set(chosen, shared.get(chosen) + (dy > 0.0 ? step : -step));
        state.activeParam = chosen;
        state.activeUntil = nowSeconds() + 1.5;
        return true;
      }
    }
  }
  return false;
}

bool Panel::pickIrAt(Shared& shared, PanelState& state, double x, double y) {
  return pointerDown(shared, state, x, y, false);
}

bool Panel::importDroppedFile(Shared& shared, PanelState& state,
                              const std::string& path) {
  const std::string lower = lowerAscii(path);
  if (lower.size() < 4 || lower.substr(lower.size() - 4) != ".wav") {
    state.notice = "Only WAV impulse responses can be dropped";
    state.noticeUntil = nowSeconds() + 2.5;
    return false;
  }
  std::error_code ec;
  const std::string dest = uniqueUserIrPath(path);
  std::filesystem::copy_file(path, dest,
                             std::filesystem::copy_options::overwrite_existing, ec);
  if (ec) {
    state.notice = "Could not import IR";
    state.noticeUntil = nowSeconds() + 2.5;
    return false;
  }
  shared.irRevision.fetch_add(1, std::memory_order_relaxed);
  scanLibrary(shared);
  int index = -1;
  for (size_t i = 0; i < irs_.size(); ++i) {
    if (irs_[i].path == dest) {
      index = static_cast<int>(i);
      break;
    }
  }
  if (index < 0) {
    state.notice = "IR imported but not found in scan";
    state.noticeUntil = nowSeconds() + 2.5;
    return false;
  }
  const uint32_t param = state.irSlot == 1 ? P_CAB_B_IR : P_CAB_A_IR;
  shared.set(param, index);
  if (state.irSlot == 1) shared.set(P_CAB_B_ON, 1);
  state.irOpen = false;
  state.notice = "Imported " + irs_[static_cast<size_t>(index)].name;
  state.noticeUntil = nowSeconds() + 2.5;
  return true;
}

void Panel::tick(const Shared& shared, PanelState& state) {
  state.last12 = std::clamp(
      static_cast<int>(std::lround(shared.get(P_LAST12))), 0, 1);
  state.inPeakLDb = shared.inPeakLDb.load(std::memory_order_relaxed);
  state.inPeakRDb = shared.inPeakRDb.load(std::memory_order_relaxed);
  state.outPeakLDb = shared.outPeakLDb.load(std::memory_order_relaxed);
  state.outPeakRDb = shared.outPeakRDb.load(std::memory_order_relaxed);
  if (!scanned_ || seenIrRevision_ != shared.irRevision.load(std::memory_order_relaxed)) {
    scanLibrary(shared);
  } else if (--state.irScanTicks <= 0) {
    state.irScanTicks = 120;
    scanLibrary(shared);
  }
  state.irScroll = std::clamp(state.irScroll, 0,
                              std::max(0, static_cast<int>(irs_.size()) - 14));
}

std::vector<Panel::WidgetRect> Panel::widgetRects() const {
  std::vector<WidgetRect> out;
  out.reserve(widgets_.size());
  for (const auto& w : widgets_) {
    WidgetRect r;
    r.param = w.param;
    const bool isKnob = w.kind == Kind::Knob || w.kind == Kind::ArtKnob ||
                        w.kind == Kind::FaceKnob || w.kind == Kind::FaceDual;
    r.x = isKnob ? w.x - w.r : w.x;
    r.y = isKnob ? w.y - w.r : w.y;
    r.w = w.w;
    r.h = w.h;
    r.r = w.r;
    r.label = w.label;
    r.knob = isKnob;
    r.toggle = w.kind == Kind::Toggle || w.kind == Kind::Power;
    out.push_back(r);
  }
  return out;
}

// ---------------------------------------------------------------------------
// Drawing: page chrome
// ---------------------------------------------------------------------------

void Panel::drawHeader(cairo_t* cr, const Shared& shared, const PanelState& state) const {
  (void)shared;
  cairo_set_source_rgb(cr, 0.060, 0.071, 0.086);
  cairo_rectangle(cr, 0, 0, kPanelWidth, 72);
  cairo_fill(cr);
  cairo_set_source_rgb(cr, kLine.r, kLine.g, kLine.b);
  cairo_set_line_width(cr, 1);
  cairo_move_to(cr, 0, 72.5);
  cairo_line_to(cr, kPanelWidth, 72.5);
  cairo_stroke(cr);

  textTracked(cr, "SUITE 5153", 38, 45, 29, 2.0, 0, kText.r, kText.g, kText.b, true);
  textTracked(cr, "EL34 · 50W · THREE CHANNEL", 40, 63, 9.5, 2.1, 0,
              kDim.r, kDim.g, kDim.b);

  drawMeter(cr, 1020, 27, 145, 20, state.inPeakLDb, state.inPeakRDb, "IN");
  drawMeter(cr, 1200, 27, 145, 20, state.outPeakLDb, state.outPeakRDb, "OUT");
}

void Panel::drawFooter(cairo_t* cr, const Shared& shared, const PanelState& state) const {
  cairo_set_source_rgb(cr, 0.060, 0.071, 0.086);
  cairo_rectangle(cr, 0, 962, kPanelWidth, 38);
  cairo_fill(cr);
  cairo_set_source_rgb(cr, kLine.r, kLine.g, kLine.b);
  cairo_set_line_width(cr, 1);
  cairo_move_to(cr, 0, 962.5);
  cairo_line_to(cr, kPanelWidth, 962.5);
  cairo_stroke(cr);

  text(cr, "SUITE 5153  ·  v0.1.0-alpha", 38, 986, 11, 0,
       kDim2.r, kDim2.g, kDim2.b, false, true);
  text(cr, "AMP  ·  PEDALS  ·  CAB  ·  DELAY + REVERB", kPanelWidth - 38, 986, 11, 2,
       kDim2.r, kDim2.g, kDim2.b, false, true);

  const double now = nowSeconds();
  std::string center;
  Col c = kMint;
  if (!state.notice.empty() && now < state.noticeUntil) {
    center = state.notice;
    c = kAmber;
  } else if (state.activeUntil > now && state.activeParam < P_COUNT) {
    const ParamSpec& s = kParamSpecs[state.activeParam];
    center = std::string(s.name) + "   " +
             formatParamValue(shared, state.activeParam, shared.get(state.activeParam));
  } else {
    center = "128-sample cab latency  ·  fixed chain";
    c = kDim;
  }
  text(cr, center, kPanelWidth * 0.5, 986, 12, 1, c.r, c.g, c.b, false, true);
}

// ---------------------------------------------------------------------------
// Drawing: pages
// ---------------------------------------------------------------------------

void Panel::drawAmpPage(cairo_t* cr, const Shared& shared, const PanelState& state) const {
  (void)state;
  const int ch = std::clamp(static_cast<int>(std::lround(shared.get(P_CHANNEL))), 0, 2);
  const Col cc = channelColor(ch);

  text(cr, "AMP", 40, 172, 27, 0, kText.r, kText.g, kText.b, true);
  text(cr, "5150III 50W EL34 MODEL", 42, 194, 10, 0, kDim.r, kDim.g, kDim.b, false, true);

  // Active-channel readout top right.
  fillRound(cr, 1330, 138, 232, 54, 8, 0.09, 0.11, 0.13, 1.0);
  strokeRound(cr, 1330, 138, 232, 54, 8, cc.r, cc.g, cc.b, 0.55, 1.2);
  cairo_set_source_rgb(cr, cc.r, cc.g, cc.b);
  cairo_arc(cr, 1357, 165, 6, 0, 2 * kPi);
  cairo_fill(cr);
  text(cr, std::string("CHANNEL ") + std::to_string(ch + 1), 1374, 158, 11, 0,
       kDim.r, kDim.g, kDim.b, false, true);
  text(cr, channelName(ch), 1374, 180, 19, 0, kText.r, kText.g, kText.b, true);

  // Head.
  if (headSurf_) {
    // Soft ellipse shadow under the head.
    cairo_save(cr);
    cairo_translate(cr, 800, 838);
    cairo_scale(cr, 1.0, 0.095);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.50);
    cairo_arc(cr, 0, 0, 610, 0, 2 * kPi);
    cairo_fill(cr);
    cairo_restore(cr);
    drawImage(cr, headSurf_, 100, 318, 1400, 515);
  } else {
    fillRound(cr, 100, 318, 1400, 515, 16, 0.10, 0.12, 0.14, 1.0);
    strokeRound(cr, 100, 318, 1400, 515, 16, kLine2.r, kLine2.g, kLine2.b, 0.8, 1.5);
    text(cr, "AMP ART PENDING", 800, 600, 26, 1, kDim.r, kDim.g, kDim.b, true);
  }

  const double k = 1400.0 / 1102.0;
  auto sx = [&](double fullX) { return 100.0 + (fullX - 25.0) * k; };
  auto sy = [&](double fullY) { return 318.0 + (fullY - 311.0) * k; };

  // Front-panel power jewel, right of Presence. Cover the baked lens so its
  // lit state follows the plugin's Power parameter.
  {
    const bool on = shared.get(P_POWER) > 0.5;
    // Centre measured from the dark lens inside the face-plate metal ring.
    const double lx = sx(1046.5), ly = sy(618.5);
    cairo_new_path(cr);
    cairo_set_source_rgb(cr, 0.035, 0.040, 0.045);
    cairo_arc(cr, lx, ly, 17.2, 0, 2 * kPi);
    cairo_fill(cr);
    if (on) {
      cairo_set_source_rgba(cr, kRed.r, kRed.g, kRed.b, 0.17);
      cairo_arc(cr, lx, ly, 36.0, 0, 2 * kPi);
      cairo_fill(cr);
      cairo_pattern_t* g = cairo_pattern_create_radial(lx - 4.0, ly - 4.6, 0.8,
                                                       lx, ly, 16.0);
      cairo_pattern_add_color_stop_rgb(g, 0.0, 1.0, 0.74, 0.68);
      cairo_pattern_add_color_stop_rgb(g, 0.30, 0.97, 0.23, 0.21);
      cairo_pattern_add_color_stop_rgb(g, 0.75, 0.58, 0.045, 0.05);
      cairo_pattern_add_color_stop_rgb(g, 1.0, 0.18, 0.012, 0.02);
      cairo_arc(cr, lx, ly, 16.0, 0, 2 * kPi);
      cairo_set_source(cr, g);
      cairo_fill(cr);
      cairo_pattern_destroy(g);
      cairo_set_source_rgba(cr, 1.0, 0.88, 0.84, 0.82);
      cairo_arc(cr, lx - 4.8, ly - 5.2, 2.8, 0, 2 * kPi);
      cairo_fill(cr);
    } else {
      cairo_set_source_rgb(cr, 0.10, 0.025, 0.025);
      cairo_arc(cr, lx, ly, 16.0, 0, 2 * kPi);
      cairo_fill(cr);
    }
    cairo_set_source_rgba(cr, 0.72, 0.75, 0.78, 0.55);
    cairo_set_line_width(cr, 1.1);
    cairo_arc(cr, lx, ly, 16.4, 0, 2 * kPi);
    cairo_stroke(cr);
  }

  // Channel indicator LEDs under the two SELECT switches.
  auto drawLed = [&](double fullX, double fullY, Col c, bool lit) {
    const double lx = sx(fullX), ly = sy(fullY);
    cairo_new_path(cr);
    cairo_set_source_rgb(cr, 0.045, 0.045, 0.045);
    cairo_arc(cr, lx, ly, 8.6, 0, 2 * kPi);
    cairo_fill(cr);
    if (lit) {
      cairo_set_source_rgba(cr, c.r, c.g, c.b, 0.24);
      cairo_arc(cr, lx, ly, 15.0, 0, 2 * kPi);
      cairo_fill(cr);
    }
    cairo_pattern_t* g = cairo_pattern_create_radial(lx - 1.6, ly - 2.0, 0.4,
                                                     lx, ly, 6.7);
    if (lit) {
      cairo_pattern_add_color_stop_rgb(g, 0.0, std::min(1.0, c.r + 0.42),
                                       std::min(1.0, c.g + 0.42),
                                       std::min(1.0, c.b + 0.42));
      cairo_pattern_add_color_stop_rgb(g, 0.45, c.r, c.g, c.b);
      cairo_pattern_add_color_stop_rgb(g, 1.0, c.r * 0.26, c.g * 0.26, c.b * 0.26);
    } else {
      cairo_pattern_add_color_stop_rgb(g, 0.0, 0.12, 0.12, 0.12);
      cairo_pattern_add_color_stop_rgb(g, 1.0, 0.035, 0.035, 0.035);
    }
    cairo_arc(cr, lx, ly, 6.7, 0, 2 * kPi);
    cairo_set_source(cr, g);
    cairo_fill(cr);
    cairo_pattern_destroy(g);
    cairo_set_source_rgba(cr, lit ? c.r : 0.35, lit ? c.g : 0.35,
                          lit ? c.b : 0.35, 0.9);
    cairo_set_line_width(cr, 1.1);
    cairo_arc(cr, lx, ly, 6.9, 0, 2 * kPi);
    cairo_stroke(cr);
    if (lit) {
      cairo_set_source_rgba(cr, 1, 1, 1, 0.62);
      cairo_arc(cr, lx - 2.0, ly - 2.3, 1.25, 0, 2 * kPi);
      cairo_fill(cr);
    }
  };
  // 1/2 SELECT: upper LED is Ch 2 (blue), lower LED is Ch 1 (green).
  drawLed(524.6, 624.8, kBlue, ch == 1);
  drawLed(524.6, 643.5, kGreen, ch == 0);
  // THREE SELECT has one red LED; the upper lens was removed from the art.
  drawLed(929.2, 642.4, kRed, ch == 2);

  // Lower control strip.
  fillRound(cr, 100, 848, 260, 100, 10, 0.075, 0.088, 0.105, 1.0);
  strokeRound(cr, 100, 848, 260, 100, 10, kLine.r, kLine.g, kLine.b, 0.8, 1.0);
  text(cr, "REAR PANEL", 112, 842, 10, 0, kDim.r, kDim.g, kDim.b, false, true);
  fillRound(cr, 560, 848, 440, 100, 10, 0.075, 0.088, 0.105, 1.0);
  strokeRound(cr, 560, 848, 440, 100, 10, kLine.r, kLine.g, kLine.b, 0.8, 1.0);
  text(cr, "PLUGIN TRIM", 574, 842, 10, 0, kDim.r, kDim.g, kDim.b, false, true);
}

void Panel::drawPedalPage(cairo_t* cr, const Shared& shared, const PanelState& state) const {
  (void)state;
  text(cr, "PEDALS", 40, 172, 27, 0, kText.r, kText.g, kText.b, true);
  text(cr, "GATE  →  COMP  →  808  →  AMP", 42, 194, 10, 0,
       kDim.r, kDim.g, kDim.b, false, true);

  auto shadow = [&](double cx, double cy, double rx) {
    cairo_save(cr);
    cairo_translate(cr, cx, cy);
    cairo_scale(cr, 1.0, 0.065);
    cairo_new_path(cr);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.50);
    cairo_arc(cr, 0, 0, rx, 0, 2 * kPi);
    cairo_fill(cr);
    cairo_restore(cr);
  };

  // Gate (NS-2 art): 393x680 at (104,220).
  if (gateBodySurf_) {
    shadow(kGateX + 196.5, kGateY + 688.0, 188.0);
    drawImage(cr, gateBodySurf_, kGateX, kGateY, 393.0, 680.0);
  } else {
    fillRound(cr, kGateX, kGateY, 393.0, 680.0, 16, 0.08, 0.09, 0.11, 1.0);
    text(cr, "GATE", kGateX + 24, kGateY + 52, 25, 0, kText.r, kText.g, kText.b, true);
  }

  // Compressor (CS-3 art): 385x680 at (608,220).
  if (compBodySurf_) {
    shadow(kCompX + 192.5, kCompY + 688.0, 182.0);
    drawImage(cr, compBodySurf_, kCompX, kCompY, 385.0, 680.0);
  } else {
    fillRound(cr, kCompX, kCompY, 385.0, 680.0, 16, 0.08, 0.09, 0.11, 1.0);
    text(cr, "COMP", kCompX + 24, kCompY + 52, 25, 0, kText.r, kText.g, kText.b, true);
  }

  // 808 (TS808 art): 428x680 at (1090,220).
  if (ts808BodySurf_) {
    shadow(kTs808X + 214.0, kTs808Y + 692.0, 205.0);
    drawImage(cr, ts808BodySurf_, kTs808X, kTs808Y, 428.0, 680.0);
  } else {
    fillRound(cr, kTs808X, kTs808Y, 428.0, 680.0, 16, 0.08, 0.09, 0.11, 1.0);
    text(cr, "808", kTs808X + 24, kTs808Y + 62, 25, 0, kText.r, kText.g, kText.b, true);
  }

  // Live red status LEDs over the baked lens positions.
  const bool gateOn = shared.get(P_GATE_ON) > 0.5;
  const bool compOn = shared.get(P_COMP_ON) > 0.5;
  const bool driveOn = shared.get(P_DRIVE_ON) > 0.5;
  // NS-2 style: CHECK/MUTE tracks the gate bypass, REDUCTION lights while
  // the gate is clamping below its threshold (using the input peak meter).
  const double gateThreshDb =
      -60.0 + 60.0 * shared.get(P_GATE_THRESH) + shared.get(P_INPUT);
  const bool gateReducing =
      gateOn && shared.inPeakLDb.load(std::memory_order_relaxed) < gateThreshDb;
  drawRedJewel(cr, gateX(656.0), gateY(96.5), 9.5, 8.0, 20.0, gateOn);
  drawRedJewel(cr, gateX(544.0), gateY(160.0), 9.5, 8.0, 20.0, gateReducing);
  drawRedJewel(cr, compX(511.5), compY(71.5), 10.5, 9.0, 24.0, compOn);
  drawRedJewel(cr, ts808X(416.0), ts808Y(317.5), 16.8, 15.0, 37.0, driveOn);

  text(cr, "Each pedal is true-bypass when its footswitch is off. Drag up/down to change a knob; double-click resets it.",
       40, 934, 11, 0, kDim2.r, kDim2.g, kDim2.b);
}

void Panel::drawCabPage(cairo_t* cr, const Shared& shared, const PanelState& state) const {
  text(cr, "CAB", 40, 172, 27, 0, kText.r, kText.g, kText.b, true);
  text(cr, "FICTIONAL IR LOADER PEDAL  ·  REAL IRs ONLY", 42, 194, 10, 0,
       kDim.r, kDim.g, kDim.b, false, true);

  // The IR-loader pedal is placed at (345,200) at 0.80 scale.
  const double px = 345.0, py = 200.0, sc = 0.80;
  if (irPedalSurf_) {
    // Soft shadow under the enclosure.
    cairo_save(cr);
    cairo_translate(cr, 806, 884);
    cairo_scale(cr, 1.0, 0.065);
    cairo_new_path(cr);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.55);
    cairo_arc(cr, 0, 0, 410, 0, 2 * kPi);
    cairo_fill(cr);
    cairo_restore(cr);
    drawImage(cr, irPedalSurf_, px, py, 922.0, 691.0);
  } else {
    fillRound(cr, px + 40, py + 30, 840, 660, 26, 0.08, 0.09, 0.11, 1.0);
    strokeRound(cr, px + 40, py + 30, 840, 660, 26, kLine2.r, kLine2.g, kLine2.b, 0.8, 1.2);
  }

  // Live display over the baked screen recess (source x 345..804, y 182..246).
  const double screenX = px + 345.0 * sc;
  const double screenY = py + 182.0 * sc;
  const double screenW = 459.0 * sc;
  const double screenH = 64.0 * sc;
  const double rowH = screenH * 0.5;
  fillRound(cr, screenX, screenY, screenW, screenH, 4.5, 0.040, 0.050, 0.062, 1.0);
  strokeRound(cr, screenX, screenY, screenW, screenH, 4.5, 0.28, 0.32, 0.37, 0.9, 1.0);
  cairo_set_source_rgba(cr, 1, 1, 1, 0.05);
  cairo_set_line_width(cr, 1.0);
  cairo_move_to(cr, screenX + 8, screenY + 1.5);
  cairo_line_to(cr, screenX + screenW - 8, screenY + 1.5);
  cairo_stroke(cr);

  const uint32_t params[2] = {P_CAB_A_IR, P_CAB_B_IR};
  for (int s = 0; s < 2; ++s) {
    const double baseY = screenY + s * rowH + 17.5;
    const bool selected = state.irSlot == s;
    const Col badge = s == 0 ? kAmber : kMint;
    if (selected) {
      fillRound(cr, screenX + 4, screenY + s * rowH + 2, screenW - 8, rowH - 4,
                3.0, badge.r, badge.g, badge.b, 0.14);
    }
    text(cr, s == 0 ? "A" : "B", screenX + 14, baseY, 13.5, 0,
         badge.r, badge.g, badge.b, false, true);
    std::string name = "No IR";
    if (!irs_.empty()) {
      const int idx = std::clamp(
          static_cast<int>(std::lround(shared.get(params[s]))), 0,
          static_cast<int>(irs_.size()) - 1);
      name = irs_[static_cast<size_t>(idx)].name;
    }
    text(cr, ellipsize(name, 29), screenX + 34, baseY, 14.5, 0,
         0.93, 0.92, 0.88, false, true);
    text(cr, "›", screenX + screenW - 14, baseY + 1, 17, 2,
         0.58, 0.63, 0.68, false, true);
  }

  text(cr, "Click either IR name on the screen to open the browser. Drop a WAV to add a User IR.",
       40, 946, 11, 0, kDim2.r, kDim2.g, kDim2.b);
}

void Panel::drawTimePage(cairo_t* cr, const Shared& shared, const PanelState& state) const {
  (void)state;
  text(cr, "DELAY + REVERB", 40, 172, 27, 0, kText.r, kText.g, kText.b, true);
  text(cr, "ALEVIATE REVERB + DELAY", 42, 194, 10, 0,
       kDim.r, kDim.g, kDim.b, false, true);

  if (aleviateBodySurf_) {
    cairo_save(cr);
    cairo_translate(cr, kAleviateX + 469.0, kAleviateY + 700.0);
    cairo_scale(cr, 1.0, 0.055);
    cairo_new_path(cr);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.52);
    cairo_arc(cr, 0, 0, 480, 0, 2 * kPi);
    cairo_fill(cr);
    cairo_restore(cr);
    drawImage(cr, aleviateBodySurf_, kAleviateX, kAleviateY, 938.0, 696.0);
    // The two supplied clear-lens LEDs sit beside the REVERB/DELAY labels;
    // tint them live when their effect is engaged.
    const double lightR = 16.0 * kAleviateScale;
    drawAleviateLight(cr, alevX(326.5), alevY(673.0), lightR,
                      shared.get(P_REVERB_ON) > 0.5);
    drawAleviateLight(cr, alevX(697.0), alevY(672.5), lightR,
                      shared.get(P_DELAY_ON) > 0.5);
  } else {
    fillRound(cr, kAleviateX, kAleviateY, 938.0, 696.0, 22,
              0.78, 0.75, 0.58, 1.0);
    strokeRound(cr, kAleviateX, kAleviateY, 938.0, 696.0, 22,
                0.30, 0.28, 0.20, 0.85, 1.6);
  }

  // Host/manual tempo tag next to the BPM knob.
  text(cr, shared.hostTempo.load(std::memory_order_relaxed) ? "HOST" : "MANUAL",
       1186, 171, 8.5, 0, kDim2.r, kDim2.g, kDim2.b, false, true);
}

void Panel::drawPage(cairo_t* cr, Shared& shared, const PanelState& state) const {
  switch (state.page) {
    case 0: drawAmpPage(cr, shared, state); break;
    case 1: drawPedalPage(cr, shared, state); break;
    case 2: drawCabPage(cr, shared, state); break;
    default: drawTimePage(cr, shared, state); break;
  }
}

// ---------------------------------------------------------------------------
// Widgets
// ---------------------------------------------------------------------------

void Panel::drawKnob(cairo_t* cr, const Widget& w, double value, bool active,
                     const std::string& readoutOverride) const {
  (void)active;
  // Tre Suite flat-knob language with a realistic brushed-silver knob asset.
  // The track/value arc and label/readout placement match Tre Suite style 3.
  const ParamSpec& def = kParamSpecs[w.param];
  const double span = std::max(def.max - def.min, 1.0e-9);
  const double norm = clamp01d((value - def.min) / span);
  const double cx = w.x;
  const double cy = w.y;
  const double r = w.r;
  const bool lightPanel = w.variant == 3;

  cairo_new_path(cr);
  if (lightPanel) cairo_set_source_rgba(cr, 0.12, 0.14, 0.17, 0.34);
  else cairo_set_source_rgba(cr, 1, 1, 1, 0.12);
  cairo_set_line_width(cr, 2.2);
  cairo_arc(cr, cx, cy, r + 3.2, 135.0 * kPi / 180.0,
            405.0 * kPi / 180.0);
  cairo_stroke(cr);

  const double startAngle = 135.0 * kPi / 180.0;
  const double endAngle = (135.0 + 270.0 * norm) * kPi / 180.0;
  cairo_new_path(cr);
  if (lightPanel) cairo_set_source_rgba(cr, 0.10, 0.19, 0.32, 0.96);
  else cairo_set_source_rgba(cr, 0.94, 0.78, 0.50, 0.96);
  cairo_set_line_width(cr, 2.4);
  if (endAngle >= startAngle) cairo_arc(cr, cx, cy, r + 3.2, startAngle, endAngle);
  else cairo_arc_negative(cr, cx, cy, r + 3.2, startAngle, endAngle);
  cairo_stroke(cr);

  // Soft shadow under the physical knob.
  cairo_new_path(cr);
  cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, lightPanel ? 0.30 : 0.48);
  cairo_arc(cr, cx + 1.5, cy + 3.2, r * 1.02, 0, 2 * kPi);
  cairo_fill(cr);

  if (cairo_surface_t* silver = scaledSilver(r)) {
    // The sprite was pre-rotated so its dark pointer is at 12 o'clock and
    // cached at this exact display size; rotation is 1:1 pixels.
    const double angle = (-135.0 + 270.0 * norm) * kPi / 180.0;
    const double half = cairo_image_surface_get_width(silver) * 0.5;
    drawRotatedSprite(cr, silver, cx, cy, 1.0, half, half, angle);
  } else if (knobSurf_) {
    const double angle = (-135.0 + 270.0 * norm) * kPi / 180.0;
    drawRotatedSprite(cr, knobSurf_, cx, cy, 1.0, 43.5, 43.5, angle);
  } else {
    // Last-resort Cairo cap.
    const double angle = (135.0 + 270.0 * norm) * kPi / 180.0;
    cairo_new_path(cr);
    cairo_set_source_rgba(cr, 0.05, 0.06, 0.075, 0.98);
    cairo_arc(cr, cx, cy, r, 0, 2 * kPi);
    cairo_fill(cr);
    cairo_set_source_rgba(cr, 1, 1, 1, 0.28);
    cairo_set_line_width(cr, 1.1);
    cairo_arc(cr, cx, cy, r, 0, 2 * kPi);
    cairo_stroke(cr);
    cairo_set_source_rgba(cr, 0.98, 0.97, 0.94, 1.0);
    cairo_set_line_width(cr, 2.2);
    cairo_move_to(cr, cx + std::cos(angle) * r * 0.24, cy + std::sin(angle) * r * 0.24);
    cairo_line_to(cr, cx + std::cos(angle) * r * 0.74, cy + std::sin(angle) * r * 0.74);
    cairo_stroke(cr);
  }

  const std::string label = w.label && *w.label ? w.label : def.name;
  static const Shared kFormatOnly;
  const std::string readout = readoutOverride.empty()
                                  ? formatParamValue(kFormatOnly, w.param, value)
                                  : readoutOverride;
  if (lightPanel) {
    text(cr, label, cx, cy - r - 15.0, 9.5, 1, 0.11, 0.17, 0.28, false, true);
    text(cr, readout, cx, cy + r + 19.0, 11.5, 1, 0.10, 0.15, 0.26, false, true);
  } else {
    text(cr, label, cx, cy - r - 15.0, 9.0, 1, 0.95, 0.82, 0.58, false, true);
    text(cr, readout, cx, cy + r + 19.0, 11.5, 1, 0.94, 0.86, 0.68, false, true);
  }
}

void Panel::drawFaceKnob(cairo_t* cr, const Widget& w, const Shared& shared) const {
  const double norm = normValue(shared, w.param);
  const double angle = (-135.0 + 270.0 * norm) * kPi / 180.0;
  if (knobSurf_) {
    drawRotatedSprite(cr, knobSurf_, w.x, w.y, 1.0, 43.5, 43.5, angle);
  } else {
    // Fallback: a small dark pointer over the generated face.
    cairo_set_source_rgb(cr, 0.06, 0.07, 0.08);
    cairo_arc(cr, w.x, w.y, 21, 0, 2 * kPi);
    cairo_fill(cr);
    cairo_set_source_rgb(cr, kText.r, kText.g, kText.b);
    cairo_set_line_width(cr, 3.0);
    cairo_move_to(cr, w.x, w.y);
    cairo_line_to(cr, w.x + std::sin(angle) * 18, w.y - std::cos(angle) * 18);
    cairo_stroke(cr);
  }
}

void Panel::drawFaceDual(cairo_t* cr, const Widget& w, const Shared& shared) const {
  drawFaceKnob(cr, w, shared);
}

void Panel::drawToggle(cairo_t* cr, const Widget& w, bool on) const {
  if (w.variant == 8) {
    // The baked footswitch in the Gate/Comp/808 art is the control; the live
    // red LEDs in drawPedalPage show on/bypass state.
    (void)cr;
    (void)on;
    return;
  }
  if (w.variant == 1) {
    const double cx = w.x + w.w * 0.5;
    const double cy = w.y + w.h * 0.5;
    const double r = w.r;
    cairo_new_path(cr);
    if (pedalButtonSurf_) {
      // Realistic stomp switch: drop shadow, on-state halo, then the silver
      // pedal-button asset, all centred on the same switch geometry.
      cairo_set_source_rgba(cr, 0, 0, 0, 0.48);
      cairo_arc(cr, cx + 1.5, cy + 5.0, r + 4.5, 0, 2 * kPi);
      cairo_fill(cr);
      if (on) {
        cairo_set_source_rgba(cr, kMint.r, kMint.g, kMint.b, 0.22);
        cairo_arc(cr, cx, cy, r + 8.0, 0, 2 * kPi);
        cairo_fill(cr);
      }
      const double size = 74.0;
      drawImage(cr, pedalButtonSurf_, cx - size * 0.5, cy - size * 0.5, size, size);
      cairo_new_path(cr);
      cairo_set_source_rgba(cr, on ? kMint.r : 0.62, on ? kMint.g : 0.66,
                            on ? kMint.b : 0.71, on ? 0.98 : 0.45);
      cairo_set_line_width(cr, on ? 2.2 : 1.1);
      cairo_arc(cr, cx, cy, r + 2.8, 0, 2 * kPi);
      cairo_stroke(cr);
    } else {
      cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.40);
      cairo_arc(cr, cx, cy + 4, r + 3, 0, 2 * kPi);
      cairo_fill(cr);
      cairo_set_source_rgba(cr, 0.20, 0.23, 0.27, 1.0);
      cairo_arc(cr, cx, cy, r + 4, 0, 2 * kPi);
      cairo_fill(cr);
      cairo_pattern_t* g = cairo_pattern_create_radial(cx - r * 0.35, cy - r * 0.4, r * 0.1,
                                                       cx, cy, r);
      if (on) {
        cairo_pattern_add_color_stop_rgb(g, 0.0, 0.72, 0.95, 0.83);
        cairo_pattern_add_color_stop_rgb(g, 1.0, 0.14, 0.43, 0.34);
      } else {
        cairo_pattern_add_color_stop_rgb(g, 0.0, 0.48, 0.52, 0.56);
        cairo_pattern_add_color_stop_rgb(g, 1.0, 0.13, 0.15, 0.18);
      }
      cairo_arc(cr, cx, cy, r, 0, 2 * kPi);
      cairo_set_source(cr, g);
      cairo_fill(cr);
      cairo_pattern_destroy(g);
      cairo_set_source_rgba(cr, on ? kMint.r : 0.6, on ? kMint.g : 0.65,
                            on ? kMint.b : 0.7, on ? 1.0 : 0.5);
      cairo_set_line_width(cr, on ? 2.0 : 1.0);
      cairo_arc(cr, cx, cy, r + 4, 0, 2 * kPi);
      cairo_stroke(cr);
    }
    if (w.label && *w.label) {
      text(cr, w.label, cx, cy + r + 28, 12, 1, on ? kMint.r : kDim.r,
           on ? kMint.g : kDim.g, on ? kMint.b : kDim.b, false, true);
      text(cr, on ? "ON" : "BYPASS", cx, cy + r + 44, 9.5, 1,
           kDim2.r, kDim2.g, kDim2.b, false, true);
    }
    return;
  }
  fillRound(cr, w.x, w.y, w.w, w.h, w.h * 0.5,
            on ? 0.12 : 0.08, on ? 0.25 : 0.09, on ? 0.22 : 0.11, 1.0);
  strokeRound(cr, w.x, w.y, w.w, w.h, w.h * 0.5,
              on ? kMint.r : kLine2.r, on ? kMint.g : kLine2.g,
              on ? kMint.b : kLine2.b, on ? 0.9 : 0.7, 1.0);
  text(cr, w.label ? w.label : "", w.x + 16, w.y + w.h * 0.5 + 4, 10.5, 0,
       on ? kMint.r : kDim.r, on ? kMint.g : kDim.g, on ? kMint.b : kDim.b, false, true);
  const double kx = w.x + w.w - w.h * 0.5;
  const double ky = w.y + w.h * 0.5;
  cairo_set_source_rgb(cr, on ? kMint.r : 0.24, on ? kMint.g : 0.27,
                       on ? kMint.b : 0.31);
  cairo_arc(cr, kx, ky, w.h * 0.32, 0, 2 * kPi);
  cairo_fill(cr);
  cairo_set_source_rgb(cr, 0.92, 0.90, 0.86);
  cairo_arc(cr, kx + (on ? w.h * 0.14 : -w.h * 0.14), ky, w.h * 0.21, 0, 2 * kPi);
  cairo_fill(cr);
}

void Panel::drawChannelTab(cairo_t* cr, const Widget& w, int activeChannel) const {
  const int ch = static_cast<int>(std::lround(w.value));
  const bool active = ch == activeChannel;
  const Col c = channelColor(ch);
  fillRound(cr, w.x, w.y, w.w, w.h, 10,
            active ? 0.11 : 0.075, active ? 0.14 : 0.088,
            active ? 0.17 : 0.105, 1.0);
  strokeRound(cr, w.x, w.y, w.w, w.h, 10,
              active ? c.r : kLine.r, active ? c.g : kLine.g,
              active ? c.b : kLine.b, active ? 0.95 : 0.7, active ? 1.6 : 1.0);
  if (active) {
    fillRound(cr, w.x + 16, w.y + w.h - 3, w.w - 32, 3, 1.5, c.r, c.g, c.b, 0.95);
  }
  cairo_set_source_rgb(cr, active ? c.r : kDim2.r, active ? c.g : kDim2.g,
                       active ? c.b : kDim2.b);
  cairo_arc(cr, w.x + 24, w.y + w.h * 0.5, 5, 0, 2 * kPi);
  cairo_fill(cr);
  text(cr, w.label ? w.label : "", w.x + 40, w.y + w.h * 0.5 + 5, 15, 0,
       active ? kText.r : kDim.r, active ? kText.g : kDim.g,
       active ? kText.b : kDim.b, false, true);
}

void Panel::drawPageTab(cairo_t* cr, const Widget& w, bool active) const {
  text(cr, w.label ? w.label : "", w.x + 4, w.y + 25, 12, 0,
       active ? kMint.r : kDim.r, active ? kMint.g : kDim.g,
       active ? kMint.b : kDim.b, false, true);
  if (active) {
    fillRound(cr, w.x + 2, w.y + 36, w.w - 26, 3, 1.5, kMint.r, kMint.g, kMint.b, 0.95);
  }
}

void Panel::drawButton(cairo_t* cr, const Widget& w, bool active) const {
  fillRound(cr, w.x, w.y, w.w, w.h, 7,
            active ? 0.14 : 0.075, active ? 0.27 : 0.09,
            active ? 0.23 : 0.11, 1.0);
  strokeRound(cr, w.x, w.y, w.w, w.h, 7,
              active ? kMint.r : kLine2.r, active ? kMint.g : kLine2.g,
              active ? kMint.b : kLine2.b, active ? 0.9 : 0.65, 1.0);
  text(cr, w.label ? w.label : "", w.x + w.w * 0.5, w.y + w.h * 0.5 + 4, 11, 1,
       active ? kMint.r : kDim.r, active ? kMint.g : kDim.g,
       active ? kMint.b : kDim.b, false, true);
}

void Panel::drawWidget(cairo_t* cr, const Widget& w, const Shared& shared,
                       const PanelState& state) const {
  const double now = nowSeconds();
  const bool active = state.activeParam == w.param && state.activeUntil > now;
  switch (w.kind) {
    case Kind::Power: {
      const double cx = w.x + w.w * 0.5;
      const double cy = w.y + w.h * 0.5;
      const bool on = shared.get(w.param) > 0.5;
      cairo_set_source_rgb(cr, 0.07, 0.085, 0.10);
      cairo_arc(cr, cx, cy, w.r + 3, 0, 2 * kPi);
      cairo_fill(cr);
      cairo_set_source_rgba(cr, on ? kMint.r : 0.38, on ? kMint.g : 0.42,
                            on ? kMint.b : 0.47, on ? 0.95 : 0.6);
      cairo_set_line_width(cr, on ? 2.0 : 1.2);
      cairo_arc(cr, cx, cy, w.r + 3, 0, 2 * kPi);
      cairo_stroke(cr);
      cairo_set_source_rgb(cr, on ? 0.14 : 0.10, on ? 0.34 : 0.12,
                           on ? 0.29 : 0.14);
      cairo_arc(cr, cx, cy, w.r - 3, 0, 2 * kPi);
      cairo_fill(cr);
      cairo_set_source_rgb(cr, on ? kMint.r : kDim.r, on ? kMint.g : kDim.g,
                           on ? kMint.b : kDim.b);
      cairo_set_line_width(cr, 2.4);
      cairo_arc(cr, cx, cy, 7.0, -kPi * 0.35, kPi * 1.35);
      cairo_stroke(cr);
      cairo_move_to(cr, cx, cy - 10);
      cairo_line_to(cr, cx, cy - 2);
      cairo_stroke(cr);
      break;
    }
    case Kind::PageTab:
      drawPageTab(cr, w, state.page == static_cast<int>(std::lround(w.value)));
      break;
    case Kind::ChannelTab:
      drawChannelTab(cr, w, std::clamp(static_cast<int>(std::lround(shared.get(P_CHANNEL))), 0, 2));
      break;
    case Kind::ChannelButton:
      // The physical SELECT button is part of the face-plate art; the widget
      // is its transparent click target. LEDs are drawn in drawAmpPage.
      break;
    case Kind::IrSelect:
      // Screen-row targets (variant 1) are drawn by drawCabPage.
      if (w.variant != 1) drawButton(cr, w, false);
      break;
    case Kind::Mode:
      drawButton(cr, w, std::fabs(shared.get(w.param) - w.value) < 0.5);
      break;
    case Kind::Close:
      drawButton(cr, w, false);
      break;
    case Kind::Action:
      drawButton(cr, w, false);
      break;
    case Kind::IrRow:
      break;
    case Kind::Toggle:
      drawToggle(cr, w, shared.get(w.param) > 0.5);
      break;
    case Kind::ArtKnob: {
      const double norm = normValue(shared, w.param);
      const double angle = (-135.0 + 270.0 * norm) * kPi / 180.0;
      cairo_surface_t* sprite = nullptr;
      cairo_surface_t* body = nullptr;
      if (w.variant == 0) sprite = ts808KnobSurf_;
      else if (w.variant == 1) {
        body = bossKnobGateBodySurf_;
        sprite = bossKnobGatePointerSurf_;
      } else if (w.variant == 2) {
        body = bossKnobCompBodySurf_;
        sprite = bossKnobCompPointerSurf_;
      } else if (w.variant == 3) sprite = aleviateKnobSurf_;
      if (body) {
        // The supplied Boss knob has directional lighting baked into the
        // black skirt. Keep the shaded body fixed in light space and rotate
        // only the pointer/tab overlay, so the knob spins without wobbling.
        const int bw = cairo_image_surface_get_width(body);
        const int bh = cairo_image_surface_get_height(body);
        drawImage(cr, body, w.x - bw * 0.5, w.y - bh * 0.5,
                  static_cast<double>(bw), static_cast<double>(bh));
        if (sprite) {
          const double half = cairo_image_surface_get_width(sprite) * 0.5;
          drawRotatedSprite(cr, sprite, w.x, w.y, 1.0, half, half, angle);
        }
      } else if (sprite) {
        const double half = cairo_image_surface_get_width(sprite) * 0.5;
        drawRotatedSprite(cr, sprite, w.x, w.y, 1.0, half, half, angle);
      } else {
        cairo_new_path(cr);
        cairo_set_source_rgb(cr, 0.055, 0.06, 0.065);
        cairo_arc(cr, w.x, w.y, w.r * 0.86, 0, 2 * kPi);
        cairo_fill(cr);
        cairo_set_source_rgb(cr, 0.96, 0.95, 0.92);
        cairo_set_line_width(cr, 3.0);
        cairo_move_to(cr, w.x, w.y);
        cairo_line_to(cr, w.x + std::cos(angle) * w.r * 0.65,
                      w.y + std::sin(angle) * w.r * 0.65);
        cairo_stroke(cr);
      }
      break;
    }
    case Kind::FaceKnob:
      drawFaceKnob(cr, w, shared);
      break;
    case Kind::FaceDual:
      // Kept for state compatibility; the shared Ch 1/2 shafts now use one
      // FaceKnob whose target param is resolved in layout().
      drawFaceKnob(cr, w, shared);
      break;
    case Kind::Knob: {
      const double value = shared.get(w.param);
      std::string override;
      if (w.param == P_DELAY_TIME && shared.get(P_DELAY_SYNC) > 0.5) {
        const int div = std::clamp(
            static_cast<int>(std::lround(shared.get(P_DELAY_DIV))), 0, 3);
        const double ms = 60000.0 / currentBpm(shared) * kDivBeats[div];
        char buf[48];
        std::snprintf(buf, sizeof(buf), "%s  %.0f ms", kDivNames[div], ms);
        override = buf;
      } else if (w.param == P_BPM && shared.hostTempo.load(std::memory_order_relaxed)) {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%.0f BPM",
                      static_cast<double>(shared.hostBpm.load(std::memory_order_relaxed)));
        override = buf;
      }
      drawKnob(cr, w, value, active, override);
      break;
    }
  }
}

// ---------------------------------------------------------------------------
// IR picker overlay
// ---------------------------------------------------------------------------

void Panel::drawIrPicker(cairo_t* cr, const Shared& shared,
                         const PanelState& state) const {
  cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.72);
  cairo_rectangle(cr, 0, 0, kPanelWidth, kPanelHeight);
  cairo_fill(cr);

  const double x = 250, y = 150, w = 1100, h = 720;
  fillRound(cr, x, y, w, h, 14, 0.085, 0.100, 0.120, 1.0);
  strokeRound(cr, x, y, w, h, 14, kLine2.r, kLine2.g, kLine2.b, 0.9, 1.2);
  fillRound(cr, x + 30, y + 28, 4, 34, 2, kMint.r, kMint.g, kMint.b, 0.9);
  text(cr, "IR LIBRARY", x + 46, y + 56, 25, 0, kText.r, kText.g, kText.b, true);
  text(cr, state.irSlot == 1 ? "LOAD INTO SLOT B" : "LOAD INTO SLOT A",
       x + 48, y + 78, 10, 0, kDim.r, kDim.g, kDim.b, false, true);
  text(cr, "Drop a WAV anywhere on the window to add to User IRs",
       x + w - 150, y + 56, 10, 2, kDim2.r, kDim2.g, kDim2.b);
  drawButton(cr, Widget{Kind::Close, 0, 0, 0, x + 958, y + 16, 112, 34, 0, "CLOSE", 0, -1, {}},
             false);

  const int maxScroll = std::max(0, static_cast<int>(irs_.size()) - 14);
  const int scroll = std::clamp(state.irScroll, 0, maxScroll);
  const uint32_t selParam = state.irSlot == 1 ? P_CAB_B_IR : P_CAB_A_IR;
  const int selected = static_cast<int>(std::lround(shared.get(selParam)));
  if (irs_.empty()) {
    text(cr, "No IRs found in the library.", x + w * 0.5, y + 300, 19, 1,
         kDim.r, kDim.g, kDim.b);
    return;
  }
  for (int i = 0; i < 14; ++i) {
    const int idx = scroll + i;
    if (idx >= static_cast<int>(irs_.size())) break;
    const auto& e = irs_[static_cast<size_t>(idx)];
    const double ry = 274 + i * 36;
    if (idx == selected) {
      fillRound(cr, 282, ry, 1036, 34, 6, 0.13, 0.28, 0.24, 1.0);
      strokeRound(cr, 282, ry, 1036, 34, 6, kMint.r, kMint.g, kMint.b, 0.65, 1.0);
    } else if (idx == state.irHover) {
      fillRound(cr, 282, ry, 1036, 34, 6, 0.14, 0.17, 0.20, 1.0);
    }
    Col gc = kDim2;
    if (e.group == "TK Signature") gc = kAmber;
    else if (e.group == "CC0 Jester Dyne") gc = kMint;
    else if (e.group == "User") gc = Col{0.70, 0.56, 0.90};
    cairo_set_source_rgb(cr, gc.r, gc.g, gc.b);
    cairo_arc(cr, 302, ry + 17, 3.5, 0, 2 * kPi);
    cairo_fill(cr);
    text(cr, e.group, 314, ry + 22, 10, 0, gc.r, gc.g, gc.b, false, true);
    text(cr, e.name, 470, ry + 23, 14, 0,
         idx == selected ? kText.r : kText.r * 0.86,
         idx == selected ? kText.g : kText.g * 0.86,
         idx == selected ? kText.b : kText.b * 0.86, false, idx == selected);
    if (idx == selected) {
      text(cr, "ACTIVE", 1294, ry + 22, 9.5, 2, kMint.r, kMint.g, kMint.b, false, true);
    }
  }
  if (maxScroll > 0) {
    const double trackX = 1330, trackY = 278, trackH = 14 * 36 - 4;
    fillRound(cr, trackX, trackY, 4, trackH, 2, 0.18, 0.21, 0.25, 1.0);
    const double thumbH = std::max(30.0, trackH * 14.0 / irs_.size());
    const double thumbY = trackY + (trackH - thumbH) * (double)scroll / maxScroll;
    fillRound(cr, trackX, thumbY, 4, thumbH, 2, kMint.r, kMint.g, kMint.b, 0.8);
  }
  text(cr, std::to_string(irs_.size()) + " IRs  ·  scroll to browse",
       x + 34, y + h - 26, 10.5, 0, kDim2.r, kDim2.g, kDim2.b);
}

// ---------------------------------------------------------------------------
// Main draw
// ---------------------------------------------------------------------------

void Panel::draw(cairo_t* cr, Shared& shared, const PanelState& state) {
  layout(shared, state);

  // Background: cached flat colour + radial ambient gradient, blitted 1:1.
  ensureBackground();
  if (bgSurf_) {
    cairo_set_source_surface(cr, bgSurf_, 0, 0);
    cairo_paint(cr);
  } else {
    cairo_set_source_rgb(cr, kBg.r, kBg.g, kBg.b);
    cairo_rectangle(cr, 0, 0, kPanelWidth, kPanelHeight);
    cairo_fill(cr);
  }

  drawHeader(cr, shared, state);
  drawPage(cr, shared, state);

  for (const auto& w : widgets_) {
    if (w.kind == Kind::IrRow || w.kind == Kind::Close) continue;
    drawWidget(cr, w, shared, state);
  }

  if (state.irOpen) drawIrPicker(cr, shared, state);
  drawFooter(cr, shared, state);
}

} // namespace s5153
