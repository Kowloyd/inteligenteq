# Resonance Hunter

Adaptive resonance detection, tracking and suppression as a VST3, Audio Unit and standalone application. C++20, JUCE 8, 64-bit processing, zero latency.

![Main page](docs/images/1-main.png)

| Document | Content |
|---|---|
| [docs/UPUTSTVO.md](docs/UPUTSTVO.md) | Build, instalacija i korišćenje (na našem jeziku) |
| [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) | Signal flow, threads, algorithms, design decisions |
| [docs/STATUS.md](docs/STATUS.md) | What is verified, what is pending, measured figures |
| [docs/DEPENDENCIES.md](docs/DEPENDENCIES.md) | Third-party code and licences: read before selling the plug-in |

## Build

CMake 3.22+ and a C++20 compiler. JUCE 8.0.15 is downloaded automatically; use `-DRH_JUCE_PATH=/path/to/JUCE` for a local copy.

| Platform | Command | Needs |
|---|---|---|
| macOS (arm64 + x86_64) | `scripts/build-macos.sh`, then `scripts/install-macos.sh` | Xcode 15+ |
| Windows x64 | `powershell -File scripts/build-windows.ps1` | Visual Studio 2022, C++ workload |
| Linux x64 | `scripts/build-linux.sh` | packages listed in the script |
| DSP core only, no JUCE | `cmake --preset core-only && cmake --build --preset core-only && ctest --preset core-only` | any C++20 compiler |

Each platform's binaries must be built on that platform. GitHub Actions: `windows.yml` builds and tests the Windows version on every push to `main` and attaches the result to the run. `macos-linux.yml` does the same for the other platforms, only when started by hand.

## Tests

`ctest` runs four suites: `dsp` (algorithms on synthetic signals), `realtime` (no allocation or waiting on the audio thread), `model` (presets, profiles, state, hybrid workflow, editor) and `plugin_vst3` (hosts the built VST3). On Linux the last two need a display with a window manager; the build script arranges one. `rh_benchmark [seconds]` prints detection, tracking and CPU figures for the machine it runs on.

## Before a release

Replace the placeholder identity in `cmake/Plugin.cmake` (`COMPANY_NAME`, `BUNDLE_ID`, `PLUGIN_MANUFACTURER_CODE`). Changing them after users have saved sessions makes hosts lose the plug-in. Installers: `packaging/`.
