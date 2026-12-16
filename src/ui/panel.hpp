// Suite 5153 — Cairo editor panel
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cairo.h>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "dsp/ir_library.hpp"
#include "params.hpp"

namespace s5153 {

constexpr int kPanelWidth = 1600;
constexpr int kPanelHeight = 1000;

struct PanelState {
  int page = 0; // 0 Amp, 1 Pedals, 2 Cab, 3 Delay+Reverb
  int last12 = 0; // last selected Clean/Crunch channel (for ONE/TWO return)
  uint32_t activeParam = 0;
  uint32_t hoverParam = 0;
  double activeUntil = 0.0;
  uint32_t lastClickParam = 0xffffffffu;
  double lastClickTime = -10.0;

  float inPeakLDb = -120.0f;
  float inPeakRDb = -120.0f;
  float outPeakLDb = -120.0f;
  float outPeakRDb = -120.0f;

  int irSlot = 0;       // 0 = A, 1 = B
  bool irOpen = false;
  int irScroll = 0;
  int irHover = -1;
  int irScanTicks = 0;
  std::string notice;
  double noticeUntil = 0.0;
};

class Panel {
public:
  Panel();
  ~Panel();
  Panel(const Panel&) = delete;
  Panel& operator=(const Panel&) = delete;

  // resourceDir contains fonts/, ui/ and irs/.
  void loadFont(const std::string& resourceDir);
  void tick(const Shared& shared, PanelState& state);
  void draw(cairo_t* cr, Shared& shared, const PanelState& state);

  bool pointerDown(Shared& shared, PanelState& state, double x, double y,
                   bool fine = false);
  bool pointerMove(Shared& shared, PanelState& state, double x, double y,
                   bool fine = false);
  void pointerUp();
  bool wheel(Shared& shared, PanelState& state, double x, double y, double dy);
  bool importDroppedFile(Shared& shared, PanelState& state,
                         const std::string& path);

  // Kept for host UI glue; Suite 5153 uses double-click reset, not text entry.
  void beginTextEntry(Shared&, PanelState&, double, double) {}
  static constexpr int kTextEnter = 1;
  static constexpr int kTextEscape = 2;
  static constexpr int kTextBackspace = 3;
  bool textKey(Shared&, PanelState&, int, char) { return false; }

  bool dragging() const { return dragParam_ != 0xffffffffu; }

  struct WidgetRect {
    uint32_t param = 0;
    double x = 0.0;
    double y = 0.0;
    double w = 0.0;
    double h = 0.0;
    double r = 0.0;
    const char* label = "";
    bool knob = false;
    bool toggle = false;
  };
  std::vector<WidgetRect> widgetRects() const;

private:
  enum class Kind {
    Knob,
    ArtKnob,
    FaceKnob,
    FaceDual,
    Toggle,
    Power,
    ChannelTab,
    ChannelButton,
    PageTab,
    IrSelect,
    IrRow,
    Mode,
    Close,
    Action,
  };

  struct Widget {
    Kind kind = Kind::Knob;
    uint32_t param = 0;
    uint32_t param2 = 0; // FaceDual: inner (Ch 1) knob
    double value = 0.0;  // Mode/Channel target
    double x = 0.0;
    double y = 0.0;
    double w = 0.0;
    double h = 0.0;
    double r = 0.0;
    const char* label = "";
    int variant = 0; // 0 pill, 1 footswitch, 2 small led, 3 row
    int index = -1;  // IrRow / Group index
    std::string text;
  };

  void layout(const Shared& shared, const PanelState& state);
  void addKnob(uint32_t param, double x, double y, double r, const char* label,
               int variant = 0);
  void addToggle(uint32_t param, double x, double y, double w, double h,
                 const char* label, int variant = 0);
  void addMode(uint32_t param, double x, double y, double w, double h,
               const char* label, double value);
  void addAction(double x, double y, double w, double h, const char* label,
                 int action, int index = -1);
  bool hit(const Widget& w, double x, double y, uint32_t* chosenParam = nullptr) const;
  void activate(Shared& shared, PanelState& state, const Widget& w, double x,
                double y);
  void beginDrag(const Widget& w, uint32_t param, double x, double y, bool fine);
  bool pickIrAt(Shared& shared, PanelState& state, double x, double y);
  void applyIrToSlot(Shared& shared, PanelState& state, int index);

  void drawPage(cairo_t* cr, Shared& shared, const PanelState& state) const;
  void drawAmpPage(cairo_t* cr, const Shared& shared, const PanelState& state) const;
  void drawPedalPage(cairo_t* cr, const Shared& shared, const PanelState& state) const;
  void drawCabPage(cairo_t* cr, const Shared& shared, const PanelState& state) const;
  void drawTimePage(cairo_t* cr, const Shared& shared, const PanelState& state) const;
  void drawHeader(cairo_t* cr, const Shared& shared, const PanelState& state) const;
  void drawTabs(cairo_t* cr, const Shared& shared, const PanelState& state) const;
  void drawFooter(cairo_t* cr, const Shared& shared, const PanelState& state) const;
  void drawIrPicker(cairo_t* cr, const Shared& shared, const PanelState& state) const;
  void drawWidget(cairo_t* cr, const Widget& w, const Shared& shared,
                  const PanelState& state) const;
  void drawKnob(cairo_t* cr, const Widget& w, double value, bool active,
                const std::string& readoutOverride = {}) const;
  void drawFaceKnob(cairo_t* cr, const Widget& w, const Shared& shared) const;
  void drawFaceDual(cairo_t* cr, const Widget& w, const Shared& shared) const;
  void drawToggle(cairo_t* cr, const Widget& w, bool on) const;
  void drawChannelTab(cairo_t* cr, const Widget& w, int activeChannel) const;
  void drawPageTab(cairo_t* cr, const Widget& w, bool active) const;
  void drawButton(cairo_t* cr, const Widget& w, bool active) const;
  void drawMeter(cairo_t* cr, double x, double y, double w, double h,
                 float dbL, float dbR, const char* label) const;
  void drawImage(cairo_t* cr, cairo_surface_t* surface, double x, double y,
                 double w, double h) const;
  void drawRotatedSprite(cairo_t* cr, cairo_surface_t* surface, double cx,
                         double cy, double scale, double pivotX, double pivotY,
                         double angle) const;
  void text(cairo_t* cr, const std::string& s, double x, double y, double size,
            int align, double r, double g, double b, bool display = false,
            bool bold = false) const;
  void textTracked(cairo_t* cr, const std::string& s, double x, double y,
                   double size, double tracking, int align, double r, double g,
                   double b, bool display = false) const;
  void roundRect(cairo_t* cr, double x, double y, double w, double h, double r) const;
  void fillRound(cairo_t* cr, double x, double y, double w, double h, double r,
                 double cr_, double cg, double cb, double a = 1.0) const;
  void strokeRound(cairo_t* cr, double x, double y, double w, double h, double r,
                   double cr_, double cg, double cb, double a = 1.0,
                   double width = 1.0) const;
  double nowSeconds() const;
  void scanLibrary(const Shared& shared);
  cairo_surface_t* scaledSilver(double r) const;
  void ensureBackground();

  std::vector<Widget> widgets_;
  std::vector<IrEntry> irs_;
  uint32_t seenIrRevision_ = 0xffffffffu;
  std::string resourceDir_;
  bool scanned_ = false;

  uint32_t dragParam_ = 0xffffffffu;
  double dragStartY_ = 0.0;
  double dragLastY_ = 0.0;
  double dragStartValue_ = 0.0;
  double dragValue_ = 0.0;
  double dragDeadzone_ = 2.0;
  double dragMin_ = 0.0;
  double dragMax_ = 1.0;
  bool dragFine_ = false;
  bool dragMoved_ = false;
  double lastMotionX_ = 0.0;
  int irScrollMax_ = 0;

  cairo_surface_t* grain_ = nullptr;
  cairo_surface_t* bgSurf_ = nullptr;
  cairo_surface_t* headSurf_ = nullptr;
  cairo_surface_t* knobSurf_ = nullptr;
  cairo_surface_t* silverKnobSurf_ = nullptr;
  mutable std::vector<std::pair<int, cairo_surface_t*>> silverCache_;
  cairo_surface_t* pedalButtonSurf_ = nullptr;
  cairo_surface_t* irPedalSurf_ = nullptr;
  cairo_surface_t* ts808BodySurf_ = nullptr;
  cairo_surface_t* ts808KnobSurf_ = nullptr;
  cairo_surface_t* compBodySurf_ = nullptr;
  cairo_surface_t* gateBodySurf_ = nullptr;
  cairo_surface_t* bossKnobGateBodySurf_ = nullptr;
  cairo_surface_t* bossKnobGatePointerSurf_ = nullptr;
  cairo_surface_t* bossKnobCompBodySurf_ = nullptr;
  cairo_surface_t* bossKnobCompPointerSurf_ = nullptr;
  cairo_surface_t* aleviateBodySurf_ = nullptr;
  cairo_surface_t* aleviateKnobSurf_ = nullptr;
  void* ft_ = nullptr;
  void* ftFace_ = nullptr;
  cairo_font_face_t* font_ = nullptr;
  cairo_font_face_t* fallbackFont_ = nullptr;
};

} // namespace s5153
