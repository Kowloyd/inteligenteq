#!/usr/bin/env bash
# Builds and tests the Universal AU, VST3 and Standalone. Requires Xcode 15+ and CMake 3.22+.
set -euo pipefail
cd "$(dirname "$0")/.."
cmake --preset macos-release "$@"
cmake --build --preset macos-release --parallel
ctest --preset macos-release
echo "Results: build/macos-release/ResonanceHunter_artefacts/Release"
