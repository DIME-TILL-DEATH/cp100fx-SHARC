# Handoff — feature/native-dsp-effects

Owner requested native module migration, removal of standalone Cabinet/Presence/Output and one-run target DSP benchmark. Base dev `094962c`.

- Seven native mono/stereo FX types and native Gate; six remaining independent effects. DSP3/routing unchanged. Spring/Tone Stack branches not touched.
- Opt-in DSP Bench uses real module callbacks before audio/SPI DMA, SRAM pool and SDRAM report; fixed synthetic NAM and paced FIRA included. See [DSP TestBench](docs/dsp-testbench.md). No algorithm optimizations in this commit.
- Next: check host CI, build CCES normal Release plus benchmark with MAP, collect first target report and freeze baseline. No target cycles, MAP or listening claims yet. Separate full ISR/combined-chain admission remains pending.
