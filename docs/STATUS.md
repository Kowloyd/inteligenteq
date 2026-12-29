# Status

Verified on 2026-12-29, Linux x64, GCC 13.3, JUCE 8.0.15, in a virtual machine without audio hardware.

## Acceptance criteria

| Criterion | State |
|---|---|
| VST3 builds and loads | Verified on Linux in the bundled JUCE-based test host. No commercial DAW tried. |
| Standalone | Linux build starts. Sound through a device not tested. |
| AU in Logic Pro | **Pending.** Configured, never compiled; needs a Mac. |
| Windows x64 | Compiled with Visual Studio 2022 on GitHub Actions; all four test suites pass there, including loading the VST3. Not tried in a DAW or on a physical PC. |
| macOS build | **Pending.** Presets, scripts and CI provided, never run. |
| 32 filters, automatic / manual / hybrid | Verified by automated tests |
| Detection on real audio | **Pending.** All tests use synthetic signals. |
| Tracking, fundamental protection, memory, presets, automation | Verified by automated tests |
| Real-time safety | Zero allocations counted on the audio thread; thread, address and undefined-behaviour sanitizers clean on the DSP core |
| Editor | All pages rendered at 50, 100 and 150 %. Mouse interaction not tested by a person. |

Also pending: regression tests with licensed recordings, listening tests, tuning on real instruments, a stress test in a full session.

## Measured figures

Full output: `benchmark-linux.txt`. Default settings unless stated.

- Steady tone in noise: 18 of 18 found at 21-26 dB prominence, 16 of 20 at 17-21 dB, 10 of 22 at 12-17 dB. Defaults favour few false hits; raise Sensitivity for weaker resonances.
- Pink noise: no false engagement in two minutes.
- Synthetic three-voice music: 0.1 % of partials cut by more than 1.5 dB, deepest 4.7 dB.
- Mean time until a new resonance is treated: 0.94 s in High Precision. This is reaction time, not audio latency, which is 0 samples.
- Tracking, sweep of +-0.6 octave: 6 cents mean error at 0.1 Hz, 10-17 at 0.2 Hz, 30-58 at 0.4 Hz.
- CPU, stereo, 32 dynamic filters, share of one VM core: audio thread 4.7 % at 48 kHz and 21 % at 192 kHz. Analysis thread 9-22 %; the figures vary between runs.

## Known limits

- Multi-instance exchange works only between instances in the same process. Hosts that sandbox plug-ins separately give them nothing to share.
- A sustained electronic tone with fewer than three partials looks like a resonance. Use Ignore or a detection range.
- A strong resonance exactly on a protected partial is treated later and more gently.
- The editor uses the system font.
