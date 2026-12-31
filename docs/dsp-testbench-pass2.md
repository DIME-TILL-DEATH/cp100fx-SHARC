# DSP TestBench — Pass 2 hardware result (2026-12-31)

Owner supplied effects-opt-stage3.dat (SHA-256 9663daf18b79b1738776c017e8b2c58f0100b1db4688e118fd66d66cd3a7afb9) and cp100fx_sharc_bench.map(2).xml (SHA-256 4b8762d59ee61a6e92f51d9f9b4e6d99368f7087cc0bfe9c0d4769873228ebab). Expected source f9c0025; exact build commit not embedded. Re-decode all three original dumps.

65/65 cases, 390/390 phase hashes identical to both previous runs; 119456 blocks. Headers, state sizes, fixture CRC, jobs, misses, calls, changed blocks and peak bits identical. Zero flags, clips, nonfinite, over-budget, MODE1 failures or late pace. Only isolated module timings, not combined ISR.

| Module | mono all-phase peak B0 / P1 / P2 | stereo all-phase peak B0 / P1 / P2 |
|---|---:|---:|
| EQ | 11079 / 4201 / 4201 | 20472 / 6827 / 6827 |
| Master EQ | 6968 / 3189 / 3189 | 12233 / 4730 / 4730 |
| Chorus | 17209 / 17213 / 17213 | 18319 / 18294 / 18294 |
| Flanger | 9844 / 9848 / 6488 | 18053 / 18060 / 11340 |
| Phaser | 9236 / 9240 / 6336 | 16741 / 16748 / 10920 |
| Tremolo | 10870 / 10874 / 10874 | 19562 / 19573 / 19573 |
| Resonance Filter | 10506 / 10510 / 7948 | 19403 / 19422 / 14298 |
| Compressor | 8955 / 8959 / 8959 | 9361 / 9355 / 9355 |
| Gate | 2362 / 2362 / 2362 | — |
| NAM | 228428 / 228428 / 228428 | — |
| IR (mono-to-stereo) | — | 2937 / 2937 / 2937 |
| Early Reflections | — | 162537 / 149887 / 127565 |

Dense peaks mono/stereo P1→P2: FL 9048→5688 / 17229→10509; PH 8348→5125 / 15885→9893; RF 9733→7171 / 18693→13569. No changes in other compact timing.

ER dense peaks size0 68223→56612, size48 74835→63848, size127 79095→67776; means 60705.28→52364.32, 66953.02→58619.46, 71733.32→63490.06. Dual-voice change peak 149887→127565 (48.66% of deadline), mean 137433.75→120753.97. Natural release peak 80687→68796, same 5596 calls. Geometry setter peak 142762. ER still not admitted with A2-Full; long rings remain in qualified SDRAM.

MAP: SW16 used 52059 (+435 words vs P1, +2220 vs B0), free 40101. All other 14 memory regions have identical used/free counts. No stack high-water proof. NAM+Gate+IR+two EQ isolated peak sum remains 244755, 93.37% of deadline; 17389 hard-deadline headroom, before FX1/FX2/RV and ISR overhead.

## Pass 3 candidate

Before explicit SIMD/ASM, finish high-value exact scalar hot paths:
- Chorus: inline input HPF, type6 mid filters, phase, interpolation, Detune window/taps, three-tap sum and ramp; keep ring, coefficients, waveform tables and operation grouping. Original kernels unchanged for reference.
- Tremolo: inline waveform and gain helpers, preserve original powf/division and mono path; linked stereo skips the unused B waveform and mirrors diagnostic wave.b from A. Independent B gain smoothing retained (including after a live stereo-to-linked switch), phase B still updated, true stereo computes both waves. No public/control or output semantic change intended; internal unused diagnostic wave.b intentionally differs in linked mode.
- Compressor: inline detector and gain law, same logf/expf and peak division (no mathematical approximation).
- ER: skip tail ramp computation only when enabled and send/wet unity and dry equals target, keep original transition/retirement and natural tail logic, inline tick. No ring relocation or dual-voice policy change.
- Add focused Tremolo tests cycling all shapes and stereo/linked states against original oracle. Keep report version, 65 scenarios, 7037 words and exact output hash gate. Host CI and hardware run pending. No new measured gains claimed. Preamp/Power Amp, NAM, Gate, IR, topology unchanged. Explicit SIMD/ASM and approximate waveform math deferred until scalar measurements; any approximation requires separate bounded-error validation.

**Owner clarification (2026-12-31):** [individual effect CPU targets](dsp-effect-cpu-targets.md) supersede any interpretation of the isolated peak sum as an optimization target. All effects need not run simultaneously in A2-Full. Historical timings and arithmetic sums above remain measured/reference data only. ER uses ~5% as a provisional spatial-effect working target. Continue clean optimizations below target.


Pass 3 expanded target measurements are now recorded in [dsp-testbench-pass3.md](dsp-testbench-pass3.md). Chorus variants 2/3 not numerically accepted; all other shared hashes preserved.
