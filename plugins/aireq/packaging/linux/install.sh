#!/bin/bash
# Installs Air EQ for the current user: VST3 in ~/.vst3, standalone app in ~/.local/bin.
# Running it again with a newer version updates the installation.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
mkdir -p "$HOME/.vst3" "$HOME/.local/bin"
rm -rf "$HOME/.vst3/Air EQ.vst3"
cp -R "$HERE/Air EQ.vst3" "$HOME/.vst3/"
install -m 755 "$HERE/Air EQ" "$HOME/.local/bin/air-eq"
echo "Air EQ installed:"
echo "  VST3:       $HOME/.vst3/Air EQ.vst3"
echo "  Standalone: $HOME/.local/bin/air-eq"
echo "Restart your DAW so it rescans the plug-ins."
