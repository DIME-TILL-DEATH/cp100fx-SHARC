# Handoff — feature/native-dsp-effects

Owner requested native effect migration and ready-to-build multi-module target benchmark. Base dev `094962c`.

- Native Compressor/ER added; Preamp/Power Amp CLASSIC-only, no optimization. Delay/Reverb remain standalone; owner approved long spatial buffers in qualified SDRAM. No graph/DSP3 changes. CCES source roots source/system only.
- Hardware [Baseline 0](docs/dsp-testbench-baseline0.md), [Pass 1](docs/dsp-testbench-pass1.md), [Pass 2](docs/dsp-testbench-pass2.md) complete: 65/65 cases, 390/390 phase hashes identical, zero faults. EQ/Master EQ, FL/PH/RF, ER significantly faster. ER peak 162537→149887→127565; MAP SW16 52059 words, all data regions unchanged. Full ISR/CPU admission pending.
- Pass 3 candidate: inline Chorus/Tremolo/Compressor; skip unused linked Tremolo B waveform and settled ER tail ramps. Preserve legacy oracles, add focused Tremolo transitions; no approximation, SIMD/ASM or external ring relocation. Host CI and target run pending.
- Owner clarified optimization goals: individual modulation ≤2%, EQ ~1%, reverb ~5% of full DSP block budget; continue clean optimizations below targets. No all-effects-simultaneous A2-Full requirement. See [CPU targets](docs/dsp-effect-cpu-targets.md); ER ~5% is a working reference, not a separately approved hard limit. Combined ISR qualification is separate.
- Next: Clean/Build same TestBench, export 7037 words and MAP. Compare per-case/phase hashes, peak and mean against Pass 2 and Baseline 0. Spring/Tone Stack branches untouched.
