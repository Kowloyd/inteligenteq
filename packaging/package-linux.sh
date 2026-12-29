#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
A="$PWD/build/linux-release/ResonanceHunter_artefacts/Release"; D="$(mktemp -d)/ResonanceHunter"; mkdir -p "$D"
cp -r "$A/VST3/Resonance Hunter.vst3" "$A/Standalone/Resonance Hunter" "$D/"
printf 'Copy "Resonance Hunter.vst3" to ~/.vst3 and rescan plug-ins in your DAW.\n' > "$D/INSTALL.txt"
tar -C "$(dirname "$D")" -czf "build/ResonanceHunter-linux-x64.tar.gz" ResonanceHunter
