# Architecture

`Source/DSP` does not include JUCE and can be used or tested on its own. `Source/Core` holds parameters, state, presets and thread primitives; `Source/GUI` the editor.

## Signal flow

    input -> gain, DC removal -> (M/S encode) -> 32 filters in series -> (M/S decode) -> mix -> makeup -> monitor -> output
                                     |                    ^
                                     v                    | SlotTargets (triple buffer)
                               lock-free FIFO ----> analysis thread ----> snapshot (triple buffer) ----> editor

## Threads

| Thread | Work | Rules |
|---|---|---|
| Audio | `Engine::process` | No allocation, lock, file or wait. Reads atomics and one triple buffer. If the FIFO is full the frame is skipped and counted. |
| Analysis | `AnalysisEngine::pump` | FFT, detection, tracking, allocation of filters. Never touches filter state; it only publishes targets. |
| Message | editor, presets, state | Changes parameters, or the resonance memory under a mutex shared with the analysis thread only. |

During an offline bounce the host is faster than real time, so analysis runs inside the callback. The result is then deterministic.

## Analysis

- **Spectra.** FFT 2048, 8192 and 16384 run together, every 1024 samples (High Precision) or 512 (Low Latency). At 88.2-192 kHz the analysis path is decimated by 2 or 4, so resolution in Hz stays constant. High Precision takes < 700 Hz from FFT 16384, 700 Hz-10 kHz from 8192 and the rest from 2048; Low Latency uses 120 Hz and 1 kHz as limits.
- **Peaks.** Interpolated frequency, prominence over a one-octave median, contrast, Q with the window width removed, and *excess* over the 75th percentile of other peaks within an octave. A 1.2 s average gives a second estimate.
- **Broadband excitation.** Bow, breath and room noise break a wide resonance into flickering bins. These are found in a 1/36-octave smoothed slow spectrum. The ratio E[p²]/E[p]² separates them from passing sweeps and bursts.
- **Pitch.** Iterative harmonic-comb matching finds up to six pitches; a normalised autocorrelation confirms the dominant one. At least three matching partials are required, so a lone tone is never called a fundamental.
- **Harmonic protection.** A partial is compared with its neighbours in its own series, not with the general spectrum. It must exceed them by 8 dB (12 dB for fundamentals) to count as a resonance. Protection weakens when the same frequency stands out under several different notes, because that points to the body or the room.
- **Tracking.** Alpha-beta filter in log frequency, velocity limit, 150 ms coasting, 4 s re-acquisition. Moving tracks are extrapolated over the FFT delay.
- **Classification.** MOVING needs a wide excursion with a short path, which rejects vibrato. DYNAMIC means level spread or repetition. TRANSIENT is anything that has not outlived the analysis window plus the minimum persistence.

## Filters

Topology-preserving state-variable bells, stable under per-sample modulation. Control values change on a fixed sample grid of about 1/3 ms, independent of block size, and coefficients are interpolated in between. When a slot gets a new owner it fades to 0 dB before moving. Sidechains listen to the unfiltered input.

**Ownership.** Filters that are switched on belong to the user. Automatic mode only borrows free slots and does not write to parameters, so automation lanes are not flooded and locked settings cannot be overwritten. Hybrid shows suggestions and processes nothing until they are accepted.

**Transparency.** Overlap limit, total budget, transient protection. User filters always get their requested depth; they consume the budget first.

## Monitoring

| Mode | Signal |
|---|---|
| Processed | final output |
| Removed | conditioned input minus filtered signal |
| Difference | conditioned input minus output before the output trim (also contains loudness makeup) |
| Input / Output | level-comparable pair before the output trim |

Boost applies to Removed and Difference only, followed by a limiter that is inactive below -3 dBFS.
