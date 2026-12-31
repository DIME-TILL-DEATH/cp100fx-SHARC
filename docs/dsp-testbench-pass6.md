# Pass 6 — stereo EQ staging

The owner accepts the measured ~1.24% mono EQ and requests similar stereo performance. Keep the C mono path, no new mono optimization. See [Pass 5 hardware results](dsp-testbench-pass5.md#hardware-results--2026-12-31). Variant 2 keeps the hardware-validated assembly and packed descriptor unchanged. It removes the outer planar copy and intermediate wet staging from the stereo callback, reads dry directly from the caller until validation, uses fixed stereo stride, and combines settled unity mixing and output validation in one pass. The entire requested block (including unchanged suffix) is checked before any caller write. Faulted state remains retired as before. No change to FX ramp, coefficients, ASM arithmetic, routing or resource allocation. Keep variant 0 and 1 unchanged as same-run comparisons (additional dispatch branch may slightly affect timing).

Target TestBench 77 rows, 8333 words; compact host 75 rows. EQ/Master EQ variant 2 stereo only; 0 C, 1 prior staged ASM. Compare all phases and output hashes/peak bits against 0 and 1. Host tests use schedule model, including independent contexts, odd stereo frame lengths and nonfinite/invalid block cases. Full target build and measured speed pending. FIRA unchanged 118 words, no new accelerator test required for EQ but keep report if available. Reverb remains excluded; historical Spring reference math/no optimization unchanged. Report mean and peak in cycles and full DSP budget percentages, including transition phases; target ~3260 steady cycles for stereo EQ. If reached with parity, stop EQ optimization and proceed to other compact effects.


## Expanded Pass 6: compact modulation and ADI benchmark

The owner prefers stopping EQ near 1.24%, not chasing a few tenths of a percentage point. Keep C mono. Measure existing stereo variant 2; 1.2–1.5% with correct output is a practical close-out range (not a hard target, transition maxima separate). No further EQ assembly rewrite in this pass.

Chorus variants 8/9 are specialized triple-head block paths compared against 2/3 (legacy) and 6/7 (previously qualified batched LFO). Same phase, input, gain and float32 tap/sum order; shared cursor+delay base and inline lookup from the existing 1025-word immutable table, no extra table. Hoist mode sign and enable at block entry; retain exact dry and fade arithmetic. Host compares all 48 candidate/reference phase hashes across both families and tests populated rings, transitions and fault retirement.

Tremolo variants 6/9 compare Sine candidate to 0/3 (mono and linked stereo vs true stereo). The actual SHARC intrinsic frecipsf from builtins.h generates RECIPS, then two Newton updates compute reciprocal of shape+abs(LFO). Preserve the original shaping law and phase; no new approximation for Square or Saw. Host uses intentionally truncated binary32 reciprocal seed, not a simulator of RECIPS. Full module tests against legacy include shape/linked transitions. Target standalone waveform gate compares 1,048,704 points across 128 legal Shape values and 8193 indices, max absolute error <=1e-6. Sine hashes can change intentionally; Saw remains the previously qualified TestBench candidate. Both flags experimental only.

Independent BIQ1 stopped-audio microbenchmark: 3 fixed stable DF2 sections, 32 frames, 128 consecutive blocks, same input and state lifetime. Six rows C mono/stereo, ADI vector biquad() mono/two separate stereo channel calls, our ASM mono/SIMD stereo. Coefficients in PM in ADI vector layout; packing and oracle checks outside timing. EMUCLK elapsed minus empty interval; includes dispatch/call overhead, excludes all effect-level mix/bypass/validation and planar/interleaved conversions. Each method compared against independent scalar DF2 oracle (absolute error <=2e-6); MODE1 checked. Not a measurement of ADI's handwritten optimized example. Header 10, row 8 words, total 58 words (magic 0x42495131); method 0 C, 1 library, 2 ASM; flags 1 numerical, 2 MODE1. Export g_biquad_probe_report pointer value and g_biquad_probe_words, status 2/3/4; decoder tools/decode_biquad_probe.py. A MODE1-aborted row has unknown mean. No library in production path.

Final active profile: **84 target cases, 9089 DSP words**, 82 compact host. FIRA 118 words. BIQ1 58 words. Record Sine status/points/max_abs and Saw status/points/max_abs/max_rel; main status final publication follows all probes. All previous keys preserved. Target build/MAP and speed not yet measured. See [ADI optimization research](adi-effect-optimization.md).

## Target results — 2026-12-31

Owner-supplied dsp-opt-stage7.dat (9089 words), fira-opt-stage4.dat (118 words), cp100fx_sharc_bench.map(6).xml and biquad-opt-stage1.dat (58 zero words). Expected build fd9dc90; report has no embedded commit SHA. Main status 2, 84/84 rows, 504 phases, 151984 blocks, zero flagged rows, clips, nonfinite, over-budget, MODE1 and pace errors. All 450 shared phase hashes with Pass 5 match. All 36 EQ and 48 Chorus candidate/reference phase hashes and peak bits match. Target clock 400 MHz, block budget 262144 CCLK, 32 frames. Mean/peak percentages use entire block budget.

| Effect / variant / channels | Dense mean CCLK (%) | Dense max CCLK (%) | All-phase max CCLK (%) |
|---|---:|---:|---:|
| EQ 0 mono C | 3264 (1.245) | 3264 (1.245) | 4208 (1.605) |
| EQ 0 stereo C | 5914 (2.256) | 5914 (2.256) | 6857 (2.616) |
| EQ 1 stereo ASM | 4364 (1.665) | 4364 (1.665) | 5225 (1.993) |
| EQ 2 stereo direct ASM | 3312 (1.263) | 3312 (1.263) | 4367 (1.666) |
| Master EQ 0 mono C | 2265 (.864) | 2265 (.864) | 3193 (1.218) |
| Master EQ 0 stereo C | 3858 (1.472) | 3858 (1.472) | 4759 (1.815) |
| Master EQ 1 stereo ASM | 3366 (1.284) | 3366 (1.284) | 4054 (1.546) |
| Master EQ 2 stereo direct ASM | 2328 (.888) | 2328 (.888) | 3210 (1.225) |
| Chorus 2 mono reference | 16309 (6.221) | 16309 (6.221) | 17269 (6.588) |
| Chorus 2 stereo reference | 17693 (6.749) | 17693 (6.749) | 18369 (7.007) |
| Chorus 6 mono previous | 11284 (4.304) | 11285 (4.305) | 12211 (4.658) |
| Chorus 6 stereo previous | 12584 (4.800) | 12585 (4.801) | 13416 (5.118) |
| Chorus 8 mono block | 8729 (3.330) | 8731 (3.331) | 9454 (3.606) |
| Chorus 8 stereo block | 9558 (3.646) | 9560 (3.647) | 10335 (3.942) |
| Chorus 9 mono block | 8730 (3.330) | 8732 (3.331) | 9455 (3.607) |
| Chorus 9 stereo block | 9561 (3.647) | 9563 (3.648) | 10338 (3.944) |
| Tremolo Sine 0 mono | 6928.52 (2.643) | 7041 (2.686) | 7912 (3.018) |
| Tremolo Sine 0 linked stereo | 9229.05 (3.521) | 9454 (3.606) | 10298 (3.928) |
| Tremolo Sine 3 true stereo | 12622.02 (4.815) | 12625 (4.816) | 13522 (5.158) |
| Tremolo RECIPS 6 mono | 5712.53 (2.179) | 5825 (2.222) | 6696 (2.554) |
| Tremolo RECIPS 6 linked stereo | 8013.05 (3.057) | 8238 (3.143) | 9082 (3.465) |
| Tremolo RECIPS 9 true stereo | 10190.05 (3.887) | 10201 (3.891) | 11090 (4.230) |

EQ accepted for speed close-out, choose mono C and stereo variant 2; no further optimization to chase marginal gains. Change phase stereo EQ2 3696 (1.410%), setter 1068 cycles (0.407% of period, foreground); Master EQ2 change 2539 (.969%), setter 982 (.375%). All-phase peaks are measured, not WCET; production ASM ABI/live IRQ qualification pending. Chorus variant 8/9 saves ~46% mono/stereo versus legacy; ~23–24% versus 6/7. More work toward modulation ~2% practical target. Tremolo waveform target owner readback 1048704 points, max abs 1.19209e-7 (status not supplied), below 1e-6 threshold. Each RECIPS row 2/6 hashes and 6/6 peaks match reference; intended bounded numerical change. Owner explicitly allows small LFO error; preserve shape, rate/depth, transitions, stability, no audible artifacts. No additional SRAM LUTs; one-Newton or block-specialized/control-rate candidates need independent bounded-error and actual audio qualification. No production candidate promotion yet.

MAP: SW16 72477 used / 19683 free short words (21.357% free), +4827 used vs Pass 5. mem_block2_pm32_rest 15486 used / 15746 free (+16 used); NAM pools 32768+32768 reserved, all NAM region totals unchanged. Block1 DM and heap 8192 each fully mapped, SDRAM cold 12789/11; external pool 8375808 words. Do not equate unused address regions or fully reserved pools with available general FX heap. NAM reservations protected. FIRA report byte-identical to stage3, all six isolated cases pass; IR4096 peak 99769 CCLK elapsed (38.059% period), paired IR4096+1536 peak 125146 (47.739% period), not CPU load. One accelerator domain only; no IIRA for EQ.

BIQ1 dump has the correct length but every word is zero, including required 0x42495131 magic; cannot infer library timing or status. MAP has _biquad_core_probe and globals. Re-export using current run's g_biquad_probe_report pointer value (not symbol address 0xBA436), g_biquad_probe_words, status; first word must be 0x42495131. If status 0/4 or null pointer, investigate probe execution/allocation, do not claim export mistake. This diagnostic is not a blocker for EQ speed selection. Historical Spring references remain unchanged; reverb excluded from active target.
