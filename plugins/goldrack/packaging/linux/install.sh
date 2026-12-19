#!/bin/bash
# Installs goldRack for the current user: VST3 in ~/.vst3, standalone app in ~/.local/bin.
# Running it again with a newer version updates the installation.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
mkdir -p "$HOME/.vst3" "$HOME/.local/bin"
rm -rf "$HOME/.vst3/goldRack.vst3"
cp -R "$HERE/goldRack.vst3" "$HOME/.vst3/"
install -m 755 "$HERE/goldRack" "$HOME/.local/bin/goldrack"
echo "goldRack installed:"
echo "  VST3:       $HOME/.vst3/goldRack.vst3"
echo "  Standalone: $HOME/.local/bin/goldrack"
echo "Restart your DAW so it rescans the plug-ins."
