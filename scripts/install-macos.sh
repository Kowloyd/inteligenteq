#!/usr/bin/env bash
# Copies the built plug-ins into the current user's folders and runs Apple's AU validation.
set -euo pipefail
cd "$(dirname "$0")/../build/macos-release/ResonanceHunter_artefacts/Release"
C="$HOME/Library/Audio/Plug-Ins/Components"; V="$HOME/Library/Audio/Plug-Ins/VST3"
mkdir -p "$C" "$V"
ditto "AU/Resonance Hunter.component" "$C/Resonance Hunter.component"
ditto "VST3/Resonance Hunter.vst3" "$V/Resonance Hunter.vst3"
codesign --force --deep --sign - "$C/Resonance Hunter.component" "$V/Resonance Hunter.vst3"
killall -9 AudioComponentRegistrar 2>/dev/null || true
auval -v aufx Rhn1 Rhnt
