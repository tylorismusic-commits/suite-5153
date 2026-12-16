// Suite 5153 — typed parameter values
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "params.hpp"

namespace s5153 {

inline std::string lowerText(std::string s) {
  for (char& c : s) {
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  }
  return s;
}

inline std::string trimText(const std::string& s) {
  const size_t a = s.find_first_not_of(" \t");
  if (a == std::string::npos) return {};
  const size_t b = s.find_last_not_of(" \t");
  return s.substr(a, b - a + 1);
}

inline bool isNormalizedPercent(uint32_t id) {
  switch (id) {
    case P_GATE_THRESH:
    case P_GATE_DECAY:
    case P_GATE_RANGE:
    case P_COMP_INPUT:
    case P_COMP_RATIO:
    case P_COMP_ATTACK:
    case P_COMP_RELEASE:
    case P_COMP_OUTPUT:
    case P_DRIVE_DRIVE:
    case P_DRIVE_TONE:
    case P_DRIVE_LEVEL:
    case P_DELAY_FEEDBACK:
    case P_DELAY_TONE:
    case P_DELAY_MOD:
    case P_DELAY_MIX:
    case P_DELAY_DRY:
    case P_REVERB_DECAY:
    case P_REVERB_TONE:
    case P_REVERB_MIX:
      return true;
    default:
      return false;
  }
}

inline std::string formatParamValue(const Shared&, uint32_t id, double value) {
  if (id >= P_COUNT) return {};
  const ParamSpec& s = kParamSpecs[id];
  if (s.labels.count > 0) {
    const int i = std::clamp(static_cast<int>(std::lround(value - s.min)), 0,
                             s.labels.count - 1);
    return s.labels.names[i];
  }
  char buf[64];
  if (s.toggled) return value > 0.5 ? "On" : "Off";
  if (id == P_DELAY_TIME) {
    // Matches pedal-dsp DelayCore: 20 ms + 980 ms * time.
    std::snprintf(buf, sizeof(buf), "%.0f ms", 20.0 + 980.0 * value);
    return buf;
  }
  if (id == P_BPM) {
    std::snprintf(buf, sizeof(buf), "%.0f BPM", value);
    return buf;
  }
  if (id == P_CAB_A_PAN || id == P_CAB_B_PAN) {
    if (std::fabs(value) < 0.5) return "Centre";
    std::snprintf(buf, sizeof(buf), "%s %.0f%%",
                  value < 0.0 ? "L" : "R", std::fabs(value));
    return buf;
  }
  if (id == P_CAB_A_IR || id == P_CAB_B_IR) {
    std::snprintf(buf, sizeof(buf), "IR %02d",
                  std::clamp(static_cast<int>(std::lround(value)) + 1, 1, 128));
    return buf;
  }
  if (isNormalizedPercent(id)) {
    std::snprintf(buf, sizeof(buf), "%.0f%%", value * 100.0);
    return buf;
  }
  if (s.unit && std::strcmp(s.unit, "dB") == 0) {
    std::snprintf(buf, sizeof(buf), "%+.1f dB", value);
    return buf;
  }
  if (s.max <= 10.0 && s.min >= 0.0) {
    std::snprintf(buf, sizeof(buf), "%.1f", value);
    return buf;
  }
  std::snprintf(buf, sizeof(buf), "%.2f", value);
  return buf;
}

inline std::string formatEditValue(const Shared& shared, uint32_t id,
                                   double value) {
  return formatParamValue(shared, id, value);
}

inline bool parseParamValue(const Shared&, uint32_t id,
                            const std::string& raw, double* out) {
  if (!out || id >= P_COUNT) return false;
  const ParamSpec& s = kParamSpecs[id];
  const std::string text = lowerText(trimText(raw));
  if (text.empty()) return false;

  for (int i = 0; i < s.labels.count; ++i) {
    if (text == lowerText(s.labels.names[i])) {
      *out = s.min + i;
      return true;
    }
  }
  if (text == "on" || text == "true" || text == "yes") {
    *out = 1.0;
    return true;
  }
  if (text == "off" || text == "false" || text == "no") {
    *out = 0.0;
    return true;
  }
  if (text == "center" || text == "centre" || text == "c") {
    *out = 0.0;
    return true;
  }

  char* end = nullptr;
  double v = std::strtod(text.c_str(), &end);
  if (end == text.c_str()) return false;
  if (id == P_DELAY_TIME && text.find("ms") != std::string::npos) {
    v = (v - 20.0) / 980.0;
  } else if (isNormalizedPercent(id) && end && *end == '%') {
    v /= 100.0;
  }
  *out = clampParam(id, v);
  return true;
}

} // namespace s5153
