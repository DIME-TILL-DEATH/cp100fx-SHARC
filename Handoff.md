# Handoff — feature/native-dsp-effects

Owner requested native effect migration and ready-to-build multi-module target benchmark. Base dev `094962c`.

- Native Compressor/ER added; Preamp/Power Amp CLASSIC-only, no optimization. Delay/Reverb remain standalone; owner approved long spatial buffers in qualified SDRAM. No graph/DSP3 changes. CCES source roots source/system only.
- Owner delivered full hardware TestBench Baseline 0 (65/65, zero flags) and MAP. See [measured baseline](docs/dsp-testbench-baseline0.md). Exact build SHA not embedded. Full ISR/CPU admission still pending.
- Pass 1 candidate: settled-unity loops for all eight compact effects, exact fixed-length EQ/Master EQ filter helpers, ER tap/SDRAM/FIR64 hot path, independent frozen FIR reference. No numerical approximation, no NAM/Gate/IR or CLASSIC changes. Host CI and new hardware results pending.
- Next: Clean/Build same TestBench, run/export 7037 words and MAP. Compare per-case/phase hashes, peak and mean against owner baseline; no speedup or parity claims until measured. Spring/Tone Stack branches untouched.
