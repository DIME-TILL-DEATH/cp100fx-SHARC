# Handoff — feature/native-dsp-effects

Owner requested native effect migration, a ready-to-build unified target benchmark, and removal of Cabinet/Presence/Output. Base dev `094962c`.

- Native Compressor now joins the batch; Preamp and Power Amp moved to native CLASSIC-only modules, excluded from current CCES A2-Full/TestBench source entries and optimization, retained host parity/bank tests. No DSP3/menu changes. Only Delay/Early Reflections/Reverb remain in the independent library. Spring/Tone Stack branches unchanged.
- Checked-in CCES configuration **TestBench** (Release-derived, separate DXE, no LDR), 62 target cases. See [DSP TestBench](docs/dsp-testbench.md). No manual macros or compiler settings.
- Next: verify host CI, CCES Clean/Build TestBench and MAP, run and export flat report. No target build/timing claims. Save baseline before optimization; full combined ISR qualification pending.
