# Handoff — feature/native-dsp-effects

Owner requested native effect migration and ready-to-build multi-module target benchmark. Base dev `094962c`.

- Fixed CCES source roots (only source/system), because owner's first TestBench build picked up a local obsolete effect-library Python venv. No Python headers needed. TestBench stays Release-derived, separate DXE, no LDR.
- Owner approved SDRAM for all long spatial buffers (ER/Delay/Reverb including Spring), preserving NAM SRAM. Early Reflections native stereo, external two-ring owner and SRAM metadata, preserved dual-voice tails; added three benchmark cases and host reference test. Compressor in batch; Preamp/Power Amp CLASSIC-only, not optimized. Only Delay/Reverb remain standalone. No DSP3 or graph changes.
- 65 target rows, full dump 7037 32-bit words. Use pointer value and actual g_dsp_bench_words; see [TestBench](docs/dsp-testbench.md).
- Next: CI, owner CCES Clean/Build and MAP, run/export baseline; no target timing or successful build claim. Spring/Tone Stack branches untouched.
