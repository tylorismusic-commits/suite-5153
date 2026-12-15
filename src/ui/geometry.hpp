// Suite 5153 — editor geometry and scale quantisation
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "ui/panel.hpp"

namespace s5153 {

// 1600x1000 logical units. 100 steps gives exact integer sizes at every
// quantised scale (1600/100=16, 1000/100=10).
constexpr int kScaleSteps = 100;
constexpr int kMinScaleStep = 50;   // 0.5x
constexpr int kMaxScaleStep = 200;  // 2.0x
constexpr double kMinUiScale = static_cast<double>(kMinScaleStep) / kScaleSteps;
constexpr double kMaxUiScale = static_cast<double>(kMaxScaleStep) / kScaleSteps;

struct UiSize {
  uint32_t width;
  uint32_t height;
};

inline int scaleStep(double s) {
  const long step = std::lround(s * kScaleSteps);
  return static_cast<int>(std::min<long>(std::max<long>(step, kMinScaleStep), kMaxScaleStep));
}

inline double clampScale(double s) {
  return static_cast<double>(scaleStep(s)) / kScaleSteps;
}

inline double scaleForRequest(uint32_t width, uint32_t height) {
  const double sw = static_cast<double>(width) / kPanelWidth;
  const double sh = static_cast<double>(height) / kPanelHeight;
  const double s = std::fabs(sw - 1.0) >= std::fabs(sh - 1.0) ? sw : sh;
  return clampScale(s);
}

inline UiSize sizeForScale(double scale) {
  const int step = scaleStep(scale);
  return {static_cast<uint32_t>(kPanelWidth / kScaleSteps * step),
          static_cast<uint32_t>(kPanelHeight / kScaleSteps * step)};
}

inline UiSize snapSize(uint32_t width, uint32_t height) {
  return sizeForScale(scaleForRequest(width, height));
}

} // namespace s5153
