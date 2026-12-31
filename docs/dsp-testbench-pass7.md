# Pass 7 — modulation batch after EQ close-out

Owner approved EQ performance close-out (Pass 6 EQ C mono 3264 cycles / 1.245%, direct ASM stereo 3312 / 1.263%; Master EQ 2265 / .864%, 2328 / .888%). Remove 10 EQ/Master EQ rows and BIQ1 from active target profile, disable EQ ASM probe and exclude its assembly source in TestBench. Retain all accepted source and independent host ASM/direct regression targets. Production path remains unchanged pending live integration and IRQ qualification. No new EQ speed optimization.

Owner-supplied cp100fx_sharc_bench.map(7).xml is byte-identical to map(6), 72477 used/19683 free SW16 words (21.36% free), NAM pools and reservations unchanged. Pass 7 target MAP not yet measured.

## Candidates

- Flanger stereo variant 2/3 compare against 0/1 (triangle/sine). Both channel phases and cursors have equal initial state and advance together, with common published controls. Calculate LFO, integer/fractional delay address once per sample. Keep separate HPF, ring, feedback and ramp per channel. If phase or cursor diverges, fallback to existing path for that block. No new state, table, or change in FIR/IIR hardware ownership.
- Phaser stereo variants 5..9 compare against 0..4 (4..8 sections). Common triangle and Allpass coefficient; interleave independent L/R cascade operations in one loop, keep distinct feedback, HPF and ramp. If phase differs, fallback to existing path. No new state. This is a C paired schedule, not a claim of SIMD assembly or target cycles. First assess savings, then consider full-block ASM if needed. Mono reference untouched.
- Tremolo control variants 12/14 (mono and linked stereo Sine/Saw), 15/17 (true stereo Sine/Saw). Compare 12 against 6, 15 against 9 (RECIPS) and 14/17 against 2/5 (qualified fast Saw). All six variants use a guarded 8-sample LFO segment during settled unity; two endpoint evaluations, linear increments per sample. At current sample rate this is nominally 6103.5 segments/s for eligible full groups. Exact per-sample phase and gain smoothing retained. Do not interpolate within 0.025 cycles of shaped Sine zero crossings or Saw wrap/corners; use per-sample calculation at fast tap tempo (step > .00031), odd suffix, and bypass transitions. Square remains original per-sample threshold. No new persistent context words, LUT, audio lookahead or latency. This is a conservative first candidate, not an owner-specified minimum accuracy requirement.
- Chorus 0..9 unchanged; retain reference and two prior candidates. Next optimize further only if worthwhile. Reverb remains excluded in current target; historical Parametric and Hybrid Spring reference data remain unchanged.

## Numerical acceptance

Same-run Flanger/Phaser host compares 42 phase hashes/peak bits/call counts; require target parity before accepting. Dedicated frozen-reference native tests for each candidate cover independent contexts, valid and invalid controls, odd frame counts, bypass/fault retirement. Tremolo control-rate waveform probe checks all 128 Shape values, 513 start phases, 4 representative steps, both Sine and Saw, stereo phase pair; checks finite waveform and max absolute error <= .002, actual interpolated segment count > 0, MODE1 unchanged. This is a proposed engineering tolerance, not a user-mandated number. Native audio regression against original per-sample law uses .0031 absolute full-scale sample tolerance (max depth 1.5 times .002). Preserve exact transitions and square fronts; approximation may change hashes. Hardware speed and waveform acceptance not yet known; no new implementation promoted to production.

## Hardware export

Activate checked-in TestBench, clean rebuild, load cp100fx_sharc_bench.dxe standalone. Stop after main status 2 or 3. Use DM HEX32 stride 1, start at pointer value, not address of pointer variable. Read published count if status 3.

| Variable | Expected count |
|---|---:|
| g_dsp_bench_report | 9413 (87 rows x 108 + 17) |
| g_fira_bench_report | 118 |

Host compact 85 rows; full host retains 89 baseline rows. Existing non-EQ variant keys unchanged. For comparison with Pass 6 use decoder --common-cases, separately compare new variant pairs, expect intentional approximate Tremolo changes only. BIQ1 no longer needed. Record g_tremolo_control_probe_status, g_tremolo_control_probe_points, g_tremolo_control_probe_segments, g_tremolo_control_probe_max_abs. Expected status 2; retain previous Sine and Saw standalone checks. Send MAP; report actual steady mean/peak, transition maxima and percentage of full DSP budget; no inference from host clocks.

## Target results — 2026-12-31

Owner files: dsp-opt-stage8.dat (9413 words), fira-opt-stage5.dat (118 words), cp100fx_sharc_bench.map(8).xml. Main report v1 status 2, 87/87 cases, 522 phases, zero flags, budget misses, clips, nonfinite samples, MODE1 changes or late pacing. 400 MHz, 32 frames, 262144 cycles/block, rounded Fs 48828, PMCTL 0x00d20010, MODE1 0x01011800, empty ticks 16. All 444 common phase hashes/peak bits/call counts/blocks/fixture CRC/state words/jobs/misses match Pass 6. NAM 228426 cycles peak (87.138%); IR 3473 (1.325%), 1443 jobs, zero misses.

All percentages below are full DSP block budget. Dense peak and all-phase peak are separate, not live chain WCET.

| Variant (stereo) | Dense mean reference % | Dense mean candidate % | Dense peak ref -> candidate cycles | All-phase peak candidate % |
|---|---:|---:|---:|---:|
| FL triangle 0 -> 2 | 3.106 | 2.696 | 8142 -> 7068 | 3.016 |
| FL sine 1 -> 3 | 4.009 | 3.111 | 10510 -> 8156 | 3.431 |
| PH 4 stages 0 -> 5 | 2.700 | 2.961 | 7078 -> 7762 | 3.315 |
| PH 5 stages 1 -> 6 | 2.969 | 3.132 | 7782 -> 8210 | 3.486 |
| PH 6 stages 2 -> 7 | 3.237 | 3.303 | 8486 -> 8658 | 3.657 |
| PH 7 stages 3 -> 8 | 3.506 | 3.474 | 9190 -> 9106 | 3.828 |
| PH 8 stages 4 -> 9 | 3.774 | 3.645 | 9894 -> 9554 | 3.999 |

All 42 same-run FL/PH paired phase hashes and peak bits identical. Shared FL reduces steady cost 13.2% / 22.4% without new state, retain as preferred candidate. Shared PH C regresses 4..6 sections, only 0.9..3.4% improvement for 7..8; reject as general replacement. Next focus on whole-block paired SIMD/ASM, no IIRA. Mono PH dense 1.467..1.955%; mono FL triangle 1.719%, sine 2.170%.

| Tremolo candidate | Dense mean reference % | Dense mean new % | Dense peak reference -> new cycles | All-phase peak new % |
|---|---:|---:|---:|---:|
| Sine mono v12 | 2.181 | 1.345 | 5829 -> 8066 | 3.094 |
| Sine linked v12 | 3.059 | 1.828 | 8243 -> 9498 | 3.625 |
| Sine stereo v15 | 3.889 | 2.139 | 10206 -> 11446 | 4.457 |
| Saw mono v14 | 2.002 | 1.332 | 5253 -> 8267 | 3.154 |
| Saw linked v14 | 2.896 | 1.837 | 7603 -> 9699 | 3.700 |
| Saw stereo v17 | 3.385 | 2.316 | 8883 -> 12826 | 4.990 |

Control-rate mean savings 31.6..45.0% but every peak worsened. Eighteen phase hashes differ intentionally (three phases per candidate); six peak-bit differences across six candidates (2+2+0+1+1+0). Main report does not include separate waveform-probe status/max error; target numerical qualification remains pending. Do not select this candidate for real-time use on average cost alone. Next eliminate repeated per-sample guard/segment setup on fallback, seek bounded-cost LFO and measure all-phase peak at sharpest shaping/rates, compare max error and listening. Square unchanged (dense mono 1.589%, linked 2.449%, true stereo 2.510% peak). No extra persistent words.

Chorus block triple v8/9 remains exact against original v2/3 (all 24 paired phase hashes and peaks), and v6/7 also exact (24). Dense worst block-triple mono 8732 / 3.331%, stereo 9563 / 3.648%; all-phase 9455 / 3.607% and 10338 / 3.944%. Dense mean reduction 46.5% mono, 46.0% stereo vs original triple. Retain block candidate for further optimization; non-triple worst stereo detune 9631 / 3.674%. No changes to Chorus this pass.

MAP: SW16 64806 used, 27354 free (29.681%), prior 72477/19683; 7671 words recovered net (15342 bytes). Block2 PM32 rest 15470 used, 15762 free, +16 words free vs previous. Every other region unchanged, both NAM 32768-word pools unchanged, NAM scratch/model/ABI and FX/SDRAM reservations unchanged. TestBench, not production MAP.

FIRA report byte-identical to fira-opt-stage4.dat, status 2, 6/6 rows, 1632 windows, zero mismatches/over-period/flags. Peak elapsed period %: 64x32 0.969; 1536x16 9.755; 2048x16 12.896; IR4096x32 38.059; dual64x32 1.784; IR4096 + 1536x16 47.739. These are elapsed periods including polling/dispatch, not CPU utilization, not concurrent audio scheduling.

No source changes or production promotion in the result-recording commit. EQ optimization remains closed; historical spring results remain available. Next prioritize worst-case Tremolo, PH whole-block SIMD, FL shared candidate refinements and Chorus block triple. 
