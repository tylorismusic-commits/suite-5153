#!/usr/bin/env bash
# Remove the per-user Suite 5153 install. User IRs are kept.
set -euo pipefail
DATA_HOME="${XDG_DATA_HOME:-$HOME/.local/share}"
CLAP_DIR="${CLAP_DIR:-$HOME/.clap}"
VST3_DIR="${VST3_DIR:-$HOME/.vst3/tylorismusic}"
LV2_DIR="${LV2_DIR:-$HOME/.lv2}"
BIN_DIR="${XDG_BIN_HOME:-$HOME/.local/bin}"

rm -rf "$CLAP_DIR/Suite5153.clap" "$CLAP_DIR/Suite5153.clap.resources"
rm -rf "$VST3_DIR/Suite5153.vst3"
rm -rf "$LV2_DIR/Suite5153.lv2"
rm -f "$BIN_DIR/suite-5153"
rm -f "$DATA_HOME/applications/suite-5153.desktop"
rm -f "$DATA_HOME/icons/hicolor/scalable/apps/suite-5153.svg"
for size in 16 22 24 32 48 64 128 256; do
  rm -f "$DATA_HOME/icons/hicolor/${size}x${size}/apps/suite-5153.png"
done
if command -v update-desktop-database >/dev/null 2>&1; then
  update-desktop-database "$DATA_HOME/applications" >/dev/null 2>&1 || true
fi
if command -v kbuildsycoca6 >/dev/null 2>&1; then
  kbuildsycoca6 >/dev/null 2>&1 || true
fi
echo "Removed Suite 5153 binaries and desktop entry. Your user IRs were kept."
