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
