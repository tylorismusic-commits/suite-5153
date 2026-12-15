// Suite 5153 — bundled + user IR library discovery
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

namespace s5153 {

struct IrEntry {
  std::string name;
  std::string path;
  std::string group;
};

inline std::string lowerAscii(std::string s) {
  for (char& c : s) {
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  }
  return s;
}

inline std::filesystem::path xdgDataHome() {
  const char* xdg = std::getenv("XDG_DATA_HOME");
  if (xdg && *xdg) return std::filesystem::path(xdg);
  const char* home = std::getenv("HOME");
  if (home && *home) return std::filesystem::path(home) / ".local" / "share";
  return std::filesystem::path(".");
}

inline std::filesystem::path irUserDir() {
  return xdgDataHome() / "Suite5153" / "IRs";
}

inline bool isWavPath(const std::filesystem::path& p) {
  const std::string ext = lowerAscii(p.extension().string());
  return ext == ".wav";
}

inline std::vector<IrEntry> scanIrLibrary(const std::string& resourceDir) {
  namespace fs = std::filesystem;
  std::vector<IrEntry> out;
  std::error_code ec;
  const fs::path irRoot = fs::path(resourceDir) / "irs";

  // TK Signature IR Pack 1: keep Metal Rhythm 1 and I Am Ready as the first
  // two stable indices (the parameter defaults point at them).
  {
    const fs::path dir = irRoot / "tk";
    std::vector<fs::path> files;
    for (const auto& item : fs::directory_iterator(dir, ec)) {
      if (ec) break;
      if (item.is_regular_file(ec) && isWavPath(item.path())) {
        files.push_back(item.path());
      }
    }
    auto tkRank = [](const fs::path& p) {
      const std::string stem = p.stem().string();
      if (stem == "Metal Rhythm 1") return 0;
      if (stem == "I Am Ready") return 1;
      return 2;
    };
    std::sort(files.begin(), files.end(), [&](const fs::path& a, const fs::path& b) {
      const int ra = tkRank(a);
      const int rb = tkRank(b);
      if (ra != rb) return ra < rb;
      return lowerAscii(a.filename().string()) < lowerAscii(b.filename().string());
    });
    for (const auto& p : files) {
      out.push_back({p.stem().string(), p.string(), "TK Signature"});
    }
  }

  // Jester Dyne CC0 cabinets: one folder per cabinet, 57/121/blend variants.
  // Prefer the 48 kHz files here; the engine resamples to the host rate.
  {
    const fs::path dir = irRoot / "jester";
    std::vector<fs::path> cabs;
    for (const auto& item : fs::directory_iterator(dir, ec)) {
      if (ec) break;
      if (item.is_directory(ec)) cabs.push_back(item.path());
    }
    std::sort(cabs.begin(), cabs.end(), [](const fs::path& a, const fs::path& b) {
      return lowerAscii(a.filename().string()) < lowerAscii(b.filename().string());
    });
    for (const auto& cab : cabs) {
      const std::string cabName = cab.filename().string();
      if (cabName.empty() || cabName[0] == '.') continue;
      for (const auto& variant : {std::string("57"), std::string("121"),
                                  std::string("blend")}) {
        const fs::path wav = cab / ("cab_" + cabName + "_" + variant + ".wav");
        if (!fs::is_regular_file(wav, ec)) continue;
        std::string label = variant;
        if (variant == "blend") label = "Blend";
        out.push_back({cabName + " — " + label, wav.string(), "CC0 Jester Dyne"});
      }
    }
  }

  // User imports.
  {
    const fs::path dir = irUserDir();
    std::vector<fs::path> files;
    for (const auto& item : fs::recursive_directory_iterator(dir, ec)) {
      if (ec) break;
      if (item.is_regular_file(ec) && isWavPath(item.path())) {
        files.push_back(item.path());
      }
    }
    std::sort(files.begin(), files.end(), [](const fs::path& a, const fs::path& b) {
      return lowerAscii(a.filename().string()) < lowerAscii(b.filename().string());
    });
    for (const auto& p : files) {
      out.push_back({p.stem().string(), p.string(), "User"});
    }
  }

  return out;
}

inline int findIrIndex(const std::vector<IrEntry>& entries,
                       const std::string& name) {
  for (size_t i = 0; i < entries.size(); ++i) {
    if (entries[i].name == name) return static_cast<int>(i);
  }
  return -1;
}

inline std::string uniqueUserIrPath(const std::string& originalName) {
  namespace fs = std::filesystem;
  fs::path dir = irUserDir();
  std::error_code ec;
  fs::create_directories(dir, ec);
  std::string stem = fs::path(originalName).stem().string();
  if (stem.empty()) stem = "Imported IR";
  fs::path candidate = dir / (stem + ".wav");
  for (int n = 2; fs::exists(candidate, ec) && n < 1000; ++n) {
    candidate = dir / (stem + " (" + std::to_string(n) + ").wav");
  }
  return candidate.string();
}

} // namespace s5153
