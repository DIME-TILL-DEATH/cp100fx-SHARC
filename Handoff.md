# Handoff — feature/native-dsp-effects

Owner requested native effect migration and ready-to-build multi-module target benchmark. Base dev `094962c`.

- Native Compressor/ER added; Preamp/Power Amp CLASSIC-only, no optimization. Delay/Reverb remain standalone; owner approved long spatial buffers in qualified SDRAM. No graph/DSP3 changes. CCES source roots source/system only.
- Hardware [Baseline 0](docs/dsp-testbench-baseline0.md) and [Pass 1](docs/dsp-testbench-pass1.md) complete: 65/65 cases, 390/390 phase hashes equal, no faults. EQ and Master EQ substantially faster, other compact steady paths modestly faster; ER peak 162537→149887. MAP only SW16 +1785 words. Full ISR/CPU admission still pending.
- Pass 2 candidate: native inline FL/PH/RF hot kernels and paired ER FIR64. Original kernels and original wrap FIR reference unchanged; added paired FIR equal/unequal cursor tests. No approximation or buffer relocation. Host CI and target run pending.
- Next: Clean/Build same TestBench, export 7037 words and MAP. Compare per-case/phase hashes, peak and mean against Pass 1 and Baseline 0. Spring/Tone Stack branches untouched.
