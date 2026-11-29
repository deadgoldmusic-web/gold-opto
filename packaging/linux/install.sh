#!/usr/bin/env bash
# Gold Opto — Dead Gold Plugins — Linux installer (per-user, no root needed)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
mkdir -p "$HOME/.vst3/Dead Gold Plugins" "$HOME/.local/bin"
rm -rf "$HOME/.vst3/Dead Gold Plugins/Gold Opto.vst3"
cp -R "$HERE/Dead Gold Plugins/Gold Opto.vst3" "$HOME/.vst3/Dead Gold Plugins/"
cp "$HERE/Gold Opto" "$HOME/.local/bin/gold-opto"
chmod +x "$HOME/.local/bin/gold-opto"
echo "Installed Gold Opto VST3 to ~/.vst3/Dead Gold Plugins and the standalone app as ~/.local/bin/gold-opto"
