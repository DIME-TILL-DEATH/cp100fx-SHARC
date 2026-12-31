# Standalone Spring cycle benchmark on ADSP-21489

Independent EMUCLK test of the actual accepted scalar modules, without production CCES, SPI, Audio ISR, NAM, FIRA, clocks or codec changes. Results and resource limits: [Reverb](../../../../docs/reverb.md). Do not use this DXE as a production STM32 LDR.

## CCES target preparation

Create a separate local CCES executable project for ADSP-21489, with normal generated startup and internal SRAM linker layout. Select Release, same compiler version and optimization/floating-point options as production; preserve compiler assumptions (MODE1, SIMD, rounding) and record actual CCLK/cache settings. Use a matching board/debugger configuration, not a simulator. No application main from sharc-cces/source.

Add/link just the following existing C files to the new project:
- this directory/spring_target_bench.c
- sharc-cces/source/modules/spring/fx_reverb_spring_parametric.c for build 1, or sharc-cces/source/modules/spring/fx_reverb_spring_hybrid.c for build 2.

Set C include paths to repository-root effect-library and sharc-cces/source/modules/spring. Define SPRING_BENCH_HYBRID=0 for build 1 and =1 for build 2. These are stand-only choices, not production per-effect feature flags. Hybrid test includes actual measured 1536-tap test bank headers in the harness TU. Do not add any other effect source or the frozen test reference. No generated model or additional libraries needed except normal C runtime/math.

Build, inspect MAP: state, input/output arrays, synthetic coefficients and measured IRs must be internal SRAM, not SDRAM. Record code/const/data bank placement and size; synthetic and measured coefficients can have different placements (do not treat that difference as algorithm cost). On SHARC sizeof counts compiler C addressable units; report state_words computes sizeof(state)*CHAR_BIT/32, rounded up. Confirm with MAP. Benchmark holds extra comparison banks and results, so its whole-image memory is NOT the effect's production resource requirement.

Load the DXE directly through CCES JTAG/emulator, reset, run without stepping. Halt only after spring_bench_report.status becomes 2; no audio DMA is running. Status -1 indicates a failed operation, nonfinite output or tail timeout (completed rows retained). Do not use partial/failed results. If startup/linker settings differ, report the actual configuration.

## Cases and methodology

32-frame blocks, input L seeded noise about +/-1/32 full scale, R zero, Mix32, Dwell64, Tone100, Drip16, Tail127, Decay127. Both mono and stereo-output APIs measured independently. Input generation, output checks, statistics and control preparation outside timestamp interval. Timer pair overhead recorded separately, no automatic subtraction. No per-block printf or live debugger polling. For each configuration: reset and enable outside hot measurement, 256 warmup blocks, 4096 active dense blocks, 1024 enabled silent blocks, 256 excited blocks, disable with tails and measure active release until retired (max 20000 blocks), 256 idle bypass calls. Measures active and idle distinctly. Includes one isolated live Decay setter and enable/reset timestamp; these are not part of process cost and must not be blindly placed in ISR.

Parametric 2 rows (mono/stereo). Hybrid 12 rows:
- source=1: synthetic FIR1, FIR1024, FIR1536, FIR2048, same base coefficient address and history allocation; isolates dependence on taps and ring splits. FIR1 is only a CPU lower-cost proxy, not a no-FIR or FIRA implementation.
- source=2: actual Fisher 1536.
- source=3: actual Roland 1536.
- each with channels 1 and 2. Synthetic fixture is timing-only, not an audition IR.

Debug expression spring_bench_report:
- status=2 and rows=2 (Parametric) or 12 (Hybrid), clock_kind=1 for CCLK. PMCTL/MODE1 snapshot; record real core clock from target settings. reference_budget=262144 is production DEV_BOARD 400MHz/48828.125Hz/32 reference, not a claim that standalone project has configured those clocks.
- empty_timer: raw back-to-back timestamp pair; no correction to peaks.
- row[i]: source, taps, channels, enable_ticks, decay_set_ticks, peak, clips, nonfinite, tail_retired, checksum.
- dense / silence / release / bypass: blocks, min_ticks, mean_ticks, max_ticks, over_reference_budget, sum_low/sum_high (exact unsigned 64-bit accumulated ticks). release includes ramp down and final retiring block, not idle remainder. Dense/silence hot blocks measured independently.
- Clip counts are diagnostics of the prescribed small signal, not a universal headroom proof. Require nonfinite=0 and tail_retired=1.


`release_peak` contains the first maximum block index (zero-based), ticks, and before/after lifecycle snapshots (send/wet/dry, flags, quiet/released, controls_settled). Report status=2, header, all rows, MAP and actual CCLK/compiler flags. No target WCET guarantee. Host smoke uses SPRING_BENCH_HOST=1, not CCLK. No experimental SIMD sources or selector remain in this branch.
