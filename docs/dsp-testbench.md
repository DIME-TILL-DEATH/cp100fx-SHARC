# DSP TestBench — repeatable batch profiling

Owner decision: one compile/run per optimization pass for all integrated algorithms, not individual benchmark DXEs. All remaining algorithms are in the source tree; no effect-library remains. The target benchmark is opt-in and does not change production DSP3, slots, routing, algorithms or normal startup.

## Build and run (DEV_BOARD)

1. Checkout `feature/native-dsp-effects`, Refresh the project, select the checked-in **TestBench** build configuration (Project > Build Configurations > Set Active > TestBench), then Clean/Build. If stale generated makefiles still refer to effect-library, close/reopen the project or remove only the generated TestBench output directory and rebuild. The checked-in source entries now whitelist source and system; do not install Python headers. All defines, optimization, LDF and MAP generation are already configured; no manual macro changes. Output: `sharc-cces/TestBench/cp100fx_sharc_bench.dxe`. No LDR is generated. Debug/Release/SDRAM remain normal. Use the same configuration and MAP each iteration.
2. Load the TestBench DXE in the existing standalone ADSP-21489 debug session and run from reset. Platform clocks, SDRAM qualification and memory pools initialize as usual. READY stays inactive; no SPORT/audio/SPI DMA startup. FIRA is used by the IR case and a separate stopped-audio timing probe. After completion the program stays in a foreground loop. Do not halt or inspect changing state during measurements.
3. Inspect `g_dsp_bench_status`: 1 running, 2 complete without flagged errors, 3 completed/aborted with errors, 4 setup failure (clock or qualified SDRAM). `g_dsp_bench_report` points to a single flat SDRAM report; `g_dsp_bench_words` is the published length in 32-bit words. Export that many 32-bit data words starting at the pointer after completion, with MAP and commit/CCES flags. For a complete 91-case report expect 9845 words (39380 octets); for a failed/partial report use the actual published length, not the expected complete length. In Expressions, `g_dsp_bench_report` is the pointer value; `*g_dsp_bench_report` displays the structure and rows array. Count is the decimal value of `g_dsp_bench_words`, stride 1.
4. Save the raw dump and decoded CSV/JSON together with the exact source SHA, target, toolchain, flags and MAP. First successful run is the baseline. Compare the same module/channel/variant/phase keys, reject regressions in maximum cost or errors even when mean improves. Rebuild once after a batch of optimizations; rerun all cases.

## Scope / cases

The original compact/fixed cases call production ops. The newly staged spatial/Spring cases use serialized TestBench-only descriptors around the actual relocated kernels; not production ISR-safe ops. Only one effect is processed at a time; compact FX use the production SRAM allocator. Fixed NAM/IR backing arrays remain reserved as in the production MAP; state_words describes the typed context only, not those external backing arrays. Gate/NAM/IR use the actual fixed framework contexts. No slot menu expansion; Master EQ and RF stereo rows are research/diagnostic.

| Module ID | Variants | Shapes |
|---|---|---|
| 1 EQ | 0: all five nonzero bands, HP/LP | mono/stereo |
| 2 Master EQ | 0: three nonzero bands | mono/stereo |
| 3 Chorus | 0..5: six legacy types | mono/stereo |
| 4 Flanger | 0/1: triangle/sine | mono/stereo |
| 5 Phaser | 0..4: stages selectors | mono/stereo |
| 6 Tremolo | 0..2: three waveforms linked; 3..5 stereo modulation | mono/stereo for 0..2, stereo only for 3..5 |
| 7 Resonance Filter | 0..6: LFO selectors, 7: envelope, 8: external; filter=v%3 | mono/stereo |
| 8 Gate | 0: raw L detector | mono |
| 9 NAM A2-Full | 0: synthetic N2P1 fixed existing comparison image; folded normal kernel | mono |
| 10 IR | 0: 4096 taps, sparse deterministic h[0],h[127],h[4095], real FIRA | mono-to-stereo |
| 11 Compressor | 0: linked stereo peak / mono L, ratio changes | mono/stereo |
| 12 Early Reflections | 0: size 0, tails off; 1: size 48→96 with dual voice, forced release; 2: size 127, natural tail | stereo |
| 13 Delay | 0: normal time heads; 1: reverse structural time switch | stereo |
| 14 Reverb Classic | mode 0, dual variant 8 | stereo |
| 15 Reverb Spatial | modes 1..3, dual 9..11 | stereo |
| 16 Reverb Nonlinear | modes 5..6, dual 13..14 | stereo |
| 17 Legacy Spring | mode 4, dual 12 (diagnostic only) | stereo |
| 18 Parametric Spring | 0 | mono/stereo |
| 19 Hybrid Spring CPU | taps 1/1024/1536/2048 | mono/stereo |

The original 65 target rows (390 phases) are retained; 26 additional spatial/Spring cases give 91 target rows (546 phases). ER metadata and FIR histories use the SRAM FX pool, two 16384-word rings use qualified SDRAM; this is owner-approved spatial buffer placement, not current A2-Full admission or target timing qualification. Its state_words includes the ring storage. Preamp and Power Amp are native CLASSIC-only modules, deliberately outside this A2-Full optimization suite; host parity tests cover both, including all Power Amp banks. Owner explicitly excluded them from optimization. This is representative branch coverage, not exhaustive parameter cross-product. NAM synthetic fixture does not establish trained model numerical parity or full-chain cost. IR sparse coefficients still submit 4096 taps; no concurrent FIRA users in the IR effect case. Calls to IR are paced with one hardware period between starts; the wait is outside measured CPU interval. The report records late pace and IR jobs/misses; no assertion of accelerator occupancy. IR hot swap, trained NAM, full ISR and combined effects with SPI traffic are separate future tests.

## Measured phases (32 frames each)

| Phase index | Blocks | Description |
|---|---:|---|
| 0 warm | 256 | enable, initial fade/warmup |
| 1 dense | 1024 | seeded non-identical L/R dyadic input, amplitude <=0.0625 |
| 2 silence | 256 | exact zeros, state decay |
| 3 change | 32 | alternating valid parameter updates before each block |
| 4 release | 16 (ER: 8192; selected Spring: 20000) | disable and fade-out; ER release input is zero |
| 5 off | 128 | needs_process check only; no callback should run |

Each block's raw EMUCLK interval includes needs_process, optional sidechain and process (including snapshot publication, bypass and transactional scratch). Input generation, setter, sample validation/hash, report writes and IR pacing excluded. Setter max ticks and init/reset/enable/disable ticks recorded separately. NAM init ticks include image construction/load/reset; IR stage preparation is not included in init ticks. Empty timer interval reported, never subtracted. CPU and asynchronous FIRA time are not interchangeable. CCLK/budget derived from PMCTL and board clock, not independently measured.

ER variant 1 changes size once at the beginning of change phase, then changes mix; both voices are measured. Release forces tails off before disabling (both setter operations included in disable_ticks). Variant 2 retains natural tails with 8192 zero-input blocks to cover the 3-second quiet requirement. Every phase reports min/max, index of max, 64-bit total split into two words (mean=total/blocks), over-budget count, changed/called blocks, peak bits, sample-bit FNV hash, clips/nonfinite, MODE1 mismatch and late pacing. Clip counts are diagnostics, not automatically a failure. The hash is a reproducibility signal, not a numerical equivalence proof; preserve independent host oracle and target listening/regression tests. Report flags: 1 setup, 2 parameter, 4 callback fault, 8 MODE1, 16 nonfinite, 32 not idle, 64 over budget, 128 late IR pacing, 256 unexpected state. MODE1 mismatch stops further cases. Zero flags do not establish WCET.

## Report layout v1

17 header words, 108 words per row: 12 row metadata words and 6 × 16 phase words. See `source/bench/dsp_bench.h`. Every field is 32 bits; peak_bits is IEEE float32 bit representation, other words unsigned. Header clock_kind=1 target EMUCLK, 0 host fake. Export only g_dsp_bench_words words, not the unused capacity. Decode with `python tools/decode_dsp_bench.py dump.txt --csv result.csv` (whitespace-separated hexadecimal 32-bit words, no address columns), or `--binary-le` for explicitly little-endian 32-bit binary. CSV contains one row per case/phase, including baseline comparison keys. Save the first complete target report with `python tools/decode_dsp_bench.py baseline.txt --csv baseline.csv > baseline.json`. For later passes run `python tools/decode_dsp_bench.py pass1.txt --baseline baseline.json --delta-csv delta.csv > pass1.json`. The default comparator rejects incomplete/flagged or fake-clock reports, different clock/MODE1/PMCTL, fixture or case/phase/block sets. Use explicit --common-cases for the expanded report, which requires complete reports and unflagged matching cases. It reports max/mean/size/setter deltas, hash and call changes, and percentage of the block budget. It does not certify numerical parity or impose an arbitrary tolerance; inspect all positive peak deltas and changed hashes alongside the actual regression tests and MAP. A debugger dump with address/ASCII columns must first be converted to the documented word stream, not guessed by the decoder.

## Exporting the report

After status is 2 or 3, suspend the DSP, read the FIRA probe variables described below as well, then open Expressions and read `g_dsp_bench_report` (pointer value, not its address), `g_dsp_bench_words` and `g_dsp_bench_status`. In the CCES Memory view use that pointer as a **data memory word address**. Export the published count of consecutive 32-bit words. Preferred format: text, one or more hexadecimal words per line, without address/ASCII columns; alternatively a raw little-endian 32-bit binary. CCES releases differ in available memory export actions; if only a formatted memory listing is available, retain the original listing with addresses (do not hand edit) for conversion. Send the original dump plus generated MAP and any build errors; no need to run the decoder yourself. The physical SHARC word address is not a host byte address. Do not export the pointer variable itself or the unused capacity. If status is 4, send the three Expressions values and SDRAM/PMCTL diagnostics instead.

## Verification and limitations

Host `make -C sharc-cces/tests/fx test`, word-test and sanitize include the 89 compact/spatial cases and FIRA geometry probe with a fake monotonic clock. These validate case scheduling, parameters, calls, report geometry and retirement only. NAM/IR are not emulated by this harness. Actual CCES build, MAP, target clock and FIRA pacing, target report and combined ISR acceptance pending. Do not infer measured speedups from host runs.

## Measured baseline and optimization iterations

[Baseline 0](dsp-testbench-baseline0.md), [Pass 1](dsp-testbench-pass1.md) and [Pass 2 hardware results / Pass 3 candidate](dsp-testbench-pass2.md) record the first three successful owner hardware runs and optimization scope. Keep report v1 and original case keys unchanged; compare prior 65 cases with --common-cases after expansion. Compare phase hashes as well as mean/peak timing; any changed hash needs a numerical investigation before acceptance. No combined ISR claim.

## Individual effect performance criteria

Follow the [owner CPU targets](dsp-effect-cpu-targets.md): modulation ≤2%, EQ ~1%, reverb ~5% per instance, not a sum of all effects in A2-Full. Report mono/stereo peak as percent of the report's budget, steady and transition peaks separately, and remaining margin to each target. Continue clean optimizations even below target. No report schema change is required. Combined ISR admission for supported configurations remains a separate qualification.

Owner priority update (2026-12-31): all performance reports must state mean and measured peak CPU load as percentages of the full DSP block budget, alongside cycle counts, for mono/stereo and transition phases separately. Immediate compact optimization priority: EQ (including Master EQ), Tremolo and Chorus; focus on these lightweight effects meeting or only slightly exceeding category targets before distributing effort across the remaining compact effects. Continue clean improvements below targets. Accepted Parametric Spring from dev 9123ea4 is already optimized; preserve its math. Hybrid FIRA migration now proceeds in the consolidated working branch; distinguish prior compact Pass 3 candidates from new spatial baselines.


## Expanded spatial TestBench (candidate)

Existing 65 target cases retain keys, inputs and phase lengths; add 26 isolated cases: Delay normal/time-head crossfade (one extent), reverse/time structural switch (two); legacy reverb modes 0..6 one voice each and variant 8+mode predelay change with two voices; Parametric Spring mono/stereo; Hybrid CPU reference mono/stereo at synthetic 1/1024/1536/2048 taps. Total 91 target (89 host), 546 phases, report v1 unchanged, Count 9845 words, Stride 1. Spring stereo Parametric and 1536 Hybrid use 20000 zero-input release blocks to exercise natural tail/12 s cap; other new rows force Tails Off at release. Legacy dual rows measure change and release peaks separately, not continuous dual dense. Legacy Spring diagnostic only, no optimization. Spring short paths and CPU FIR reference history remain SRAM for comparable standalone baseline; long legacy rings are separate SDRAM leases, optional spare only for dual cases. Hybrid reference coefficients allocated from a second SRAM pool extent, not static maximum per module. No FIRA acceleration for Hybrid or FIR64 yet; these are CPU baselines, not production admission. TestBench configuration compiles spatial/spring sources; Debug/Release/SDRAM still exclude them. Bench-only serialized descriptors in source/bench/spatial_bench.c, no ISR-safe setters or graph admission implied. 

Decoder reports mean_budget_pct and max_budget_pct for every phase and supports explicit --common-cases for the 65-case old baseline versus expanded report, preserving clock, identity, phase count, fixture and unflagged shared-case checks. New flagged rows (e.g. over budget) are diagnostic, not silently considered accepted; complete reports with status 3 may be inspected. For future fully qualified reports use default strict comparison. Compare original compact hashes, report CPU mean/peak as % DSP, FIRA occupancy separately. No new board timing yet. Exact host reference tests after external-ring conversion passed normal and ASan/UBSan in run 52940472659; compact test failed at eval mkdir automatic variable, fixed here. Full CI for the 91-case expansion passed (run 52941005742); the FIRA-probe extension is separately validated.


### FIRA timing probe (same TestBench DXE/run)

After the last IR row retires without faults, TestBench runs a separate stopped-audio accelerator diagnostic. Six cases, 272 windows each: FIR64x32, FIR1536x16, FIR2048x16, FIR4096x32, two FIR64x32 jobs, IR4096x32 + FIR1536x16. Existing fixed IR backing is reused only after OFF/no in-flight/no handle; remaining aligned coefficient/history/output windows come from the SRAM FX pool. Sparse exact dyadic convolution checked at every output, including wrap. No audio ISR, NAM or SPORT traffic; no wait in production code. The stand deliberately polls a bounded software FIFO to completion, and reports elapsed CCLK including polling/dispatch overhead, max submit/poll call ticks, first/total completion, over-period windows, numerical mismatches, faults. This is measured isolated service latency, NOT accelerator PCLK occupancy or CPU audio load, NOT a qualified multi-client audio schedule. Fault/timeout quarantines affected DMA extents and stops this probe.

When g_dsp_bench_status is 2 or 3, suspend and export the main report as before (Count 9845 for 91 complete rows), plus g_fira_bench_report pointer, Count g_fira_bench_words (118 for six rows), Stride 1, DM hex32. g_fira_bench_status: 0 not run (IR/MODE1/incomplete main report), 1 running, 2 passed, 3 diagnostic failure, 4 setup failure. Main status remains independent of the FIRA probe. Decode with python tools/decode_fira_bench.py fira.txt --csv fira.csv. Inspect elapsed period percentage separately from submit/poll CPU callback percentages; future hardware TCB/interrupt scheduling under contention still needs qualification. Keep actual MAP and exact source SHA with both dumps. No runtime shared schedule enabled.


[Pass 3 hardware results](dsp-testbench-pass3.md) and [spatial baseline](reverb.md): full 91-row target report status 3 due to four dual-voice CPU deadline overruns. FIRA timing report export must start with 0x46495231, not CPU 0x44534231. Latest full host CI passed. No source changes in results-recording commit.


Owner clarification (2026-12-31): always include the new Parametric Spring and Hybrid Spring in reverb comparison reports, with measured mean and peak CPU % (mono/stereo separately), and explicitly label the accepted Spring math as reference/no further algorithm optimization. Hybrid FIR offload through FIRA remains a resource/pipeline integration task, not a rewrite of the accepted Spring algorithm; distinguish measured CPU FIR reference from estimated or measured accelerated results. If program code space becomes insufficient, first exclude reverb cases and their implementation from the active target benchmark, not merely skip runtime execution; retain host regressions and source. Keep all other effects including Delay, compact FX and fixed NAM/IR/Gate; retain the standalone ER module unless a further space constraint requires review. Use historical measured Spring and other Reverb results with source/build/fixture attribution while excluded. Do not displace NAM SRAM or drop compact optimization coverage to keep reverb cases. Existing 91-case build fits, but SW16 free is only 1956 short words; prepare a compact/Delay-only benchmark profile as needed for the next source-changing pass. Keep original case keys stable and report actual word count. Return to reverb after the compact optimization phase if excluded.

Correct FIRA export validated (118 words, status 2, six rows); see [target measurements](design/fira-resource-manager.md). No repeat export required.


### Compact/Delay target profile (next pass)

Owner approved excluding reverbs when program memory is tight. After the measured 97.88% SW16 occupancy, checked-in TestBench now defines `CP100FX_DSP_BENCH_REVERB=0` and excludes the six reverb source families (including their kernels) from CCES source entries. Delay normal/reverse, ER, all compact effects and fixed NAM/Gate/IR remain. Full host harness defaults to 89 rows; separate compact host executable links only Delay sources and checks 69 rows (65 base + four Chorus probes). Target 71 rows = 7685 words (67 base + four probes); separate FIRA report 118 words unchanged. The original 65 case keys and two Delay keys are retained; compare against the full report with `--common-cases` and explicitly label excluded reverb and Spring data historical. To restore the full target profile, remove the TestBench-only macro override and its reverb-specific source exclusions together; no changes to other configurations. No target build/MAP verified yet.


[Pass 4 candidate](dsp-testbench-pass4.md): TestBench-only `CP100FX_CHORUS_TRIPLE_PROBE=1` adds mono/stereo variants 6/7 for comparison with reference variants 2/3 in the same report. `CP100FX_TREMOLO_FAST_SAW=1` selects bounded-error saw candidate only in TestBench. Other builds default exact. Target waveform probe after timing publishes g_tremolo_saw_probe_status (0 not run, 1 running, 2 passed, 3 failed), g_tremolo_saw_probe_points (789504), g_tremolo_saw_probe_max_abs and g_tremolo_saw_probe_max_rel; limits 1e-6 absolute, 4e-6 relative. These are independent of main CPU and FIRA status. Export all three statuses and max errors; compare old shared keys with `--common-cases`. Decoder also outputs `chorus_probe_pairs` with same-run timing percentages and equality flags. No new board CPU timings until the actual run.


Pass 4 target results received and recorded in [Pass 4](dsp-testbench-pass4.md#hardware-results--2026-12-31): 71/71 pass, Chorus parity restored, saw probe passed, EQ timing regression. No new source or benchmark profile changes in this results commit.


### Pass 5: whole-block SHARC EQ assembly

Current TestBench adds CP100FX_EQ_ASM_PROBE=1 and four rows (EQ / Master EQ variant 1, each mono/stereo). Variant 0 is restored Pass 3 C baseline; 75 target rows (73 compact host), **8117 words**, separate FIRA still 118 words. See [Pass 5 design and acceptance](dsp-testbench-pass5.md). Full host profile without candidates still 89 cases. Source exclusion keeps experimental assembly out of production configurations. Chorus and Tremolo probes unchanged.

Pass 6 adds two stereo-only EQ/Master EQ variant 2 direct staging rows to the Pass 5 profile: 77 target rows / 8333 words, 75 compact host rows. See [Pass 6](dsp-testbench-pass6.md). All existing keys retained. Use actual published count on failure.

Expanded Pass 6 supersedes the earlier 77-row plan: 84 target rows / 9089 words, 82 compact host. Independent BIQ1 58 words, FIRA 118 words. See [Pass 6](dsp-testbench-pass6.md) for all expressions and decoder. No target timing inferred from host clocks.

Pass 7 active TestBench supersedes Pass 6: 87 target rows / 9413 words; 85 compact host. EQ/Master EQ timing cases and BIQ1 disabled by owner; independent host EQ regressions retained, historical Pass 6 results remain authoritative. FIRA 118 words. New Tremolo control-rate diagnostics and Phaser/Flanger variant mapping in [Pass 7](dsp-testbench-pass7.md).
