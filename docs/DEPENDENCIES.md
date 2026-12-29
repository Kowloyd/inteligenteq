# Dependencies

| Component | Version | Use | Licence |
|---|---|---|---|
| JUCE | 8.0.15 | Plug-in wrappers, parameters, GUI, audio devices | **AGPLv3 or commercial JUCE licence** |
| VST3 SDK | bundled with JUCE | VST3 format | MIT; "VST" is a Steinberg trademark with usage guidelines |
| AudioUnitSDK | bundled with JUCE | AU format | Apache 2.0 |
| ALSA, FreeType, Fontconfig, X11 | system | Linux only | system libraries |

All DSP code (FFT, detection, pitch, tracking, filters) is part of this project; no DSP library is used.

A closed-source release needs a commercial JUCE licence. Otherwise the whole plug-in must be published under the AGPLv3. Check the current terms at https://juce.com. This is a summary, not legal advice.
