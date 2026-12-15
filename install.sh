#!/usr/bin/env bash
# Suite 5153 — per-user Linux install
set -euo pipefail

ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
BUILD="${S5153_BUILD:-$ROOT/build}"
DATA_HOME="${XDG_DATA_HOME:-$HOME/.local/share}"
CLAP_DIR="${CLAP_DIR:-$HOME/.clap}"
VST3_DIR="${VST3_DIR:-$HOME/.vst3/tylorismusic}"
LV2_DIR="${LV2_DIR:-$HOME/.lv2}"
BIN_DIR="${XDG_BIN_HOME:-$HOME/.local/bin}"
APPS="$DATA_HOME/applications"
ICON_ROOT="$DATA_HOME/icons/hicolor"

need() { [ -e "$1" ] || { echo "Missing build artifact: $1" >&2; echo "Run: cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j" >&2; exit 1; }; }
for f in "$BUILD/Suite5153" "$BUILD/clap/Suite5153.clap" \
         "$BUILD/clap/Suite5153.clap.resources" \
         "$BUILD/vst3/Suite5153.vst3" "$BUILD/lv2/Suite5153.lv2"; do
  need "$f"
done

mkdir -p "$CLAP_DIR" "$VST3_DIR" "$LV2_DIR" "$BIN_DIR" "$APPS"

# CLAP is the source of truth; the VST3 wrapper finds it here at runtime.
rm -rf "$CLAP_DIR/Suite5153.clap" "$CLAP_DIR/Suite5153.clap.resources"
install -m 755 "$BUILD/clap/Suite5153.clap" "$CLAP_DIR/Suite5153.clap"
cp -r "$BUILD/clap/Suite5153.clap.resources" "$CLAP_DIR/Suite5153.clap.resources"

rm -rf "$VST3_DIR/Suite5153.vst3"
cp -r "$BUILD/vst3/Suite5153.vst3" "$VST3_DIR/Suite5153.vst3"

rm -rf "$LV2_DIR/Suite5153.lv2"
cp -r "$BUILD/lv2/Suite5153.lv2" "$LV2_DIR/Suite5153.lv2"

install -m 755 "$BUILD/Suite5153" "$BIN_DIR/suite-5153"

# Icons for the standalone desktop entry and docks.
mkdir -p "$ICON_ROOT/scalable/apps"
cp "$ROOT/assets/icon.svg" "$ICON_ROOT/scalable/apps/suite-5153.svg"
for size in 16 22 24 32 48 64 128 256; do
  src="$ROOT/assets/icons/suite-5153-$size.png"
  [ -f "$src" ] || continue
  mkdir -p "$ICON_ROOT/${size}x${size}/apps"
  cp "$src" "$ICON_ROOT/${size}x${size}/apps/suite-5153.png"
done

cat > "$APPS/suite-5153.desktop" <<DESKTOP
[Desktop Entry]
Type=Application
Name=Suite 5153
Comment=Three-channel 5153 amp, pedals, dual-IR cab and delay/reverb
Exec=$BIN_DIR/suite-5153
Path=$HOME
Icon=suite-5153
Terminal=false
Categories=AudioVideo;Audio;X-Jack;
Keywords=guitar;amp;amp sim;5153;el34;
StartupWMClass=Suite5153
DESKTOP

if command -v update-desktop-database >/dev/null 2>&1; then
  update-desktop-database "$APPS" >/dev/null 2>&1 || true
fi
if command -v gtk-update-icon-cache >/dev/null 2>&1; then
  gtk-update-icon-cache -f -t "$ICON_ROOT" >/dev/null 2>&1 || true
fi
if command -v kbuildsycoca6 >/dev/null 2>&1; then
  kbuildsycoca6 >/dev/null 2>&1 || true
fi

echo "Installed Suite 5153:"
echo "  CLAP      $CLAP_DIR/Suite5153.clap"
echo "  VST3      $VST3_DIR/Suite5153.vst3"
echo "  LV2       $LV2_DIR/Suite5153.lv2"
echo "  Standalone $BIN_DIR/suite-5153"
echo "Rescan plugins in your host. User IRs live in ${XDG_DATA_HOME:-$HOME/.local/share}/Suite5153/IRs."
