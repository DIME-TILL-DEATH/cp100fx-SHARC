# Pass 5 — complete EQ cascade assembly

## Scope and evidence

Legacy Reverb optimizations from feature/reverb-legacy-opt at 5adcd54 were squash-ported into the native working branch at f49aa7b. Full independent CI 52983844382 passed. The separate direct-driver FIR64 stand is archived under sharc-cces/tests/spatial/experiments/reverb/target-bench. No effect-library directory in the native tree. No merge to dev or branch deletion. Reverb remains excluded from the current target profile; no new reverb target timing.

Pass 4 combined C pairing/unrolling regressed EQ. Restore the accepted Pass 3 C code for variant 0. Historical dense peak:

| Effect | Pass 3 mono / stereo cycles | % of 262144 CCLK | Pass 4 mono / stereo cycles | % of 262144 CCLK |
|---|---:|---:|---:|---:|
| EQ | 3260 / 5887 | 1.244 / 2.246 | 3650 / 7863 | 1.392 / 3.000 |
| Master EQ | 2260 / 3829 | .862 / 1.461 | 2173 / 5271 | .829 / 2.011 |

## Whole-block candidate

One C-callable assembler routine executes HP -> five DF2 -> LP (EQ), or three DF2 (Master EQ). Section-major traversal of the private interleaved scratch block. Keep coefficients and both histories in registers for all active frames. Stereo uses independent L/R in PEx/PEy; mono uses scalar mode and the same register schedule. There are no per-sample or per-section C calls, no static assembly scratch, no new allocation, no reorder of sections or change of coefficient generation. Each section descriptor has 14 words, paired histories and a2/a1/b2/b1/b0. Packed at init and parameter snapshot apply. The experiment adds 100 words to each context, including alignment padding and selector; final layout can be compacted after acceptance.

DF2 grouping remains w=(x+w2*a2)+w1*a1, y=(w2*b2+w1*b1)+w*b0, histories w2=w1 and w1=w. HP/LP preserve first-order direct form and histories. The instruction schedule pairs multiplications and additions where SHARC register group restrictions permit, without fused multiply-add. The C wrapper retains exact wet/dry arithmetic, ramp, partial blocks, fault containment, snapshot publication and independent instance state. Assembly saves primary ABI registers/DAGs used, restores MODE1, disables interrupts only within the assembly bridge (not qualified for live ISR). The packed ABI has compile-time word-address layout checks. Assembly excluded from all non-TestBench CCES configurations.

The DF2 inner loop has eight scheduled instructions/frame; first order six. At 32 frames the static inner-body totals are EQ 1664, Master EQ 768 instructions per mono or stereo block. **Not measured cycles**: excludes entry/exit, descriptor loads, memory and loop stalls, call/return, staging, wet/dry mix, snapshot application and validation. Full module timings are the acceptance criterion, not these counts. Stereo can use both PEs; mono is assembly scalar, not a claim of mono SIMD.

ADI reference: ADSP-21489 data sheet and SHARC programming reference, CCES C/C++ library reference biquad(), biquad_trans(), iir(); multichannel SIMD examples demonstrate what hand-tuned filtering can achieve. Existing DF2 state and coefficient ordering differ from transposed DF2 and must not be changed without numerical qualification. No ADI library code copied and no library timing measured in this build.

## Tests and hardware export

Variant 0 and 1 use identical input/control schedule. Host build uses portable section-major schedule model; test_fx candidate builds compare against frozen wrappers through parameter changes, odd mono frame counts, independent instances, reset, invalid arguments and nonfinite input. Compact host benchmark checks 24 paired phase hashes, peaks and call counts. Host tests do not assemble or execute SHARC instructions.

Refresh, Clean/Build TestBench. Wait for g_dsp_bench_status=2 or 3 (or report build error). Export g_dsp_bench_report pointer, Count g_dsp_bench_words (8117 for 75 complete rows), Stride 1, DM hex32, MAP. FIRA report 118 words and saw status remain independent. Check EQ and Master EQ variant 1 versus 0 separately for each channel count, across all six phases: same hash, peak_bits, calls, zero flags/MODE1 failures/nonfinite/clips/over-budget. Compare mean/peak CCLK and percentages of 262144, including change and release, and actual stack/MAP. If hashes differ, investigate FP precision or assembly/state transfer; no acceptance solely on speed. Further live ISR latency/interrupt ABI qualification before production promotion. No hardware cycle or assembler pass claimed.

Historical excluded Spring (Pass 3 reference/no optimization): Parametric dense peak M/S 4.28/4.35%, Hybrid1536 CPU reference 22.58/22.66%. FIRA offload remains unmeasured in integrated reverb. See [reverb baseline](reverb.md).

## Hardware results — 2026-12-31

Owner provided dsp-opt-stage6.dat, fira-opt-stage3.dat, cp100fx_sharc_bench.map(5).xml (requested build e022d7f, no embedded SHA). Status 2, 75/75 rows, 450 phases, 136576 blocks, zero flagged rows, over-budget, clips, nonfinite, MODE1 and pace errors. All 426 shared phase hashes match Pass 4; all 24 same-run EQ/Master EQ candidate/reference hashes and peak bits match. This is fixture parity, not exhaustive proof. Dense mean equals measured peak in each EQ row:

| Effect | C dense cycles (%) | ASM dense cycles (%) | C / ASM all-phase peak (%) |
|---|---:|---:|---:|
| EQ mono | 3264 (1.245) | 3585 (1.368) | 1.605 / 1.684 |
| EQ stereo | 5889 (2.246) | 4339 (1.655) | 2.606 / 1.984 |
| Master EQ mono | 2265 (.864) | 2589 (.988) | 1.218 / 1.238 |
| Master EQ stereo | 3836 (1.463) | 3344 (1.276) | 1.807 / 1.538 |

Stereo dense gains 26.32% and 12.83%; mono regresses, retain C. Owner accepts mono EQ ~1.24%; stereo needs ~1080 fewer cycles for comparable load. MAP SW16 67650 used / 24510 free (26.595% free), +1962 short words vs Pass 4; all other memory region totals unchanged. EQ assembly input section 355 short words. FIRA report byte-identical to stage2, status2. Other effects remain diagnostic, no Spring retiming. No production promotion or combined ISR qualification yet.
