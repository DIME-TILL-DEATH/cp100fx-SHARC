# Standalone stereo reverb FIR64 test (ADSP-21489)

This is a hardware measurement of **only the return FIR**, not an integrated reverb or shared FIRA scheduler. Create a separate Release CCES project for the same ADSP-21489 rev 0.2 and JTAG board used for Spring; keep the same compiler/rounding settings. No codec, ISR, NAM or other FIRA clients. The existing driver is linked directly, unmodified.

Link these C sources:
- `sharc-cces/tests/spatial/experiments/reverb/target-bench/reverb_fira_bench.c`
- `sharc-cces/source/modules/spatial/kernels/reverb_common.c`
- `sharc-cces/source/modules/early_reflections/legacy_time_common.c`
- `sharc-cces/source/modules/common/legacy_dsp_utils.c`
- `sharc-cces/source/board/fira.c`

Include directories `sharc-cces/source/modules/spatial` and `sharc-cces/source/board`. No special C defines. Use the usual generated startup/LDF with internal normal-word SRAM. **Add a mapping for the driver's input section cp_ir to an internal 32-bit DM SRAM output section** (see the existing production memory.ldf INPUT_SECTIONS($OBJECTS(cp_ir)); do not copy production NAM reservations into the stand). Inspect MAP: TCB, history, causal coeff and volatile output must all be internal normal-word SRAM. No SDRAM and no other owner of FIRA. Do not start the production firmware simultaneously.

Run DXE via JTAG. Halt after `reverb_fira_report.status=2` (or negative on failure). Expand the whole report and send MAP/actual clock if available. -1 numerical mismatch, -2 submit rejected, -3 timeout, -4 unexpected poll. Do not use partial measurements as accepted. If compiler/linker errors, send the first error; this harness has not yet been built in CCES.

Two independent FIR64 channels, 32 frames/block, causal coefficient reverse of exact legacy return table. Each job uses 95-word chronological window. 256 warmup +4096 measured blocks, impulse then deterministic low-level stereo noise. Compare every output with CPU reference; max absolute <=3e-6, relative RMS <=1e-5, paired CPU exact against scalar. Raw timer overhead reported, no subtraction. All figures EMUCLK ticks:
- cpu_scalar: two existing two-span CPU FIRs.
- cpu_paired: exact same accumulation in a paired loop.
- prepare: copy two 63-word overlaps and append input, intentionally simple test-only linear windows.
- submit: sum of two fira_submit calls.
- fira_wall: both consecutive single-channel jobs from first submit through second completion; includes polling and test overhead, not CPU duty or a pipelined manager.
- timer: back-to-back timestamps.

Do not subtract wall from CPU as an asserted CPU saving: asynchronous overlap and production completion overhead are not measured. The stand uses polling only in isolated main with bounded timeout. No FIRA API or manager added to the effect. All final results belong in [docs/reverb.md](../../../../../../docs/reverb.md).
