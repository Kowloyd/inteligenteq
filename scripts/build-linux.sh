#!/usr/bin/env bash
# Debian/Ubuntu packages: build-essential cmake ninja-build git pkg-config libasound2-dev libfreetype-dev
#   libfontconfig1-dev libx11-dev libxext-dev libxrandr-dev libxinerama-dev libxcursor-dev libgl1-mesa-dev xvfb openbox
set -euo pipefail
cd "$(dirname "$0")/.."
cmake --preset linux-release "$@"
cmake --build --preset linux-release
if [ -n "${DISPLAY:-}" ]; then ctest --preset linux-release; else xvfb-run -a bash -c "openbox & sleep 2; ctest --preset linux-release"; fi
echo "Results: build/linux-release/ResonanceHunter_artefacts/Release"
