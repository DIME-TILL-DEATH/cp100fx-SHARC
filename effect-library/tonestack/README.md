# Relative NAM Tone Stack — standalone research

Only effect-library/tonestack; no CCES production project, NAM, SPI, STM32 or preset integration. Owner contract: None default, Linear Pre/Post, Marshall Post, Fender/Mark Pre; controls/capture integer 0..20 (display /2), capture default 10 (5.0), manual only. Gain is independent and before NAM. No Presence or Depth.

## Circuit model

Sources:
- https://www.pedalboard.org/images/archiv/vintage_amps/Marshall-JCM800-Lead-Mstvol-100W-2203_%28schematics%29.pdf (2203 STD, C10/11/12, VR3/4/5)
- https://schematicheaven.net/fenderamps/twin_reverb_ab763_schem.pdf and https://bench.swellamps.com/filters/fender-ab763/ (Blackface TMB; 120 pF is bright capacitor, not the 250 pF treble capacitor)
- https://cdn.imagearchive.com/boogieforum/data/attach/6/6870-Mark-IIC-Schematic-FINAL-1-.pdf (community traced IIC+, C3/4/5, R5, 250k/250k/10k controls; switches fixed off)
- https://faustlibraries.grame.fr/libs/tonestacks/ (prior art only, not copied)

Marshall has split middle track; Fender and Mark use a rheostat. Source impedances 1k/40k/45k and 1M load are approximations, not measured. Mark's optional 100k series resistor and volume bright cap excluded. Pot audio taper approximated by p^2.5, linear where indicated (Mark taper assumed); endpoints use 1 ohm. Actual taper and source/load to be verified. No tube simulation. Independent nodal oracle uses a complex frequency-domain solve represented as a real block system.


## Algorithm

- `research.js` is the historical JS circuit oracle. `node research.js` reruns fixed-parameter comparisons; `results.json` records the first host experiment.
- `node regularization.js` reruns spectral-factor design on 2106 directed corner pairs; `regularization-results.json` holds those results. For an offending cascade choose one section and replace its denominator by the stable spectral factor of |D(jw)|² + lambda |N(jw)|². First-order or second-order section order is unchanged. Choose lambda by a frequency grid followed by bounded doubling/bisection and verification of the full cascade. Of three candidates choose the least RMS deviation from the ideally clipped magnitude over 20 Hz–20 kHz. Mean errors (old global wet/dry blend -> new method) on guarded pairs: Marshall 7.59 -> 1.81 dB, Fender 9.19 -> 4.06 dB, Mark 8.82 -> 3.97 dB. Some extreme pairs still have up to 24 dB error. This is not exact inverse recovery, and spectral-factor regularization changes phase. It is an experimental choice, not a listening-qualified final algorithm.
- `design.c`: derive RC polynomials via nodal conductance matrix and three capacitor states; factor the common DC zero and RC poles; target/capture ratio is two biquads and one first-order section. Linear uses low shelf 120 Hz, peak 800 Hz Q=.7, high shelf 6 kHz, prewarped bilinear and 0.6 dB per integer step (=1.2 dB per display unit); these values are provisional. All modes use the same coefficient-design path and candidate 17.9 dB cap. Equal BMT or None is exact bypass.
- `ts_regularize`: rational Bernstein subdivision of magnitude-squared polynomials on x=w²=t/(1-t), positive denominator coefficients give a convex upper bound; depth and node limits with conservative product-of-section-peaks fallback. This is a numerical ideal-model bound, not formal interval arithmetic. Scale first two prefix transfers to <= unity with compensating gain in last section; no extra per-sample multiply. Recompute analog representation of actual rounded SOS/TPT coefficients and check continuous-frequency bound <= requested cap+0.1 dB. This checks stationary linear transfer, NOT time-domain amplitude or float roundoff under arbitrary signals. TPT internal state can exceed interstage amplitude.
- `kernel.c`: mono, caller-owned state; 2 second-order and one first-order filter for analog modes, three second-order for Linear. Algorithm dispatch outside steady-state sample loop; no per-sample divisions, pow, allocation, or cross-effect calls. SOS 13/15 multiplies before compiler optimization; TPT depends on operation scheduling. Gain has one multiply or exact neutral bypass.
- Gain candidate slopes 1.2, 1.8, 2.4 dB/display unit; default test slope 1.8, candidate limit +/-12 dB. Formula uses relative difference, not absolute pot position. Gain and Tone Stack limits are independent: +12 and +17.9 dB can stack to +29.9 dB PRE. This is NOT a recommended final joint headroom policy; fit with real captures and evaluate clipping/extrapolation before integration.
- `ts_instance` uses one history and active/pending prepared snapshots. Request serialized at block boundary, ramp 128 samples to dry, switch/reset history only at next begin_block, ramp 128 up. Latest request wins; return to active cancels pending. No interpolation of unstable coefficients and no second simultaneous filter. This may produce a brief audible dip/modulation when rapidly turning knobs; test listening and consider alternatives after CPU measurement. Input Gain ramps linearly in amplitude over 128 frames; independent of tone mode. Caller owns synchronization and routes gain before NAM, tone once at PRE or POST returned by ts_begin_block. No ISR mailbox implemented.

## Standalone host test

```sh
make -C effect-library/tonestack test
make -C effect-library/tonestack sanitize
make -C effect-library/tonestack sanitize-quick
make -C effect-library/tonestack bench
```

Actual local GCC strict C99 build (-O2 -g -Wall -Wextra -Werror -pedantic -ffp-contract=off -fno-fast-math) and full ASan/UBSan (-O1, no PIE) passed. Initial full sanitizer command timed out; independent rerun completed with exit 0. Quick sanitizer also passed. Source blob hashes in `host-results.json` match exact tested local files. Host only; not CI, not hardware.

124404 pairs at 48000 and 48828.125 Hz: all 9261 target values against center AND all capture values against center for each analog model/rate, all 27x27 corners (except equal for analog), 1024 deterministic pseudorandom pairs per analog model/rate, all 27x27 corners for both Linear modes/rates. 8846 regularized. Both SOS and TPT tested against complex reference of regularized analog cascade at 83 frequencies including DC/Nyquist. Max rounded full-band bound 17.901214/17.9001824 dB; max sampled error .00596734422/.000534649628 dB; max phase error .000546544393/6.5531881e-7 rad. Independent complex nodal ratio error 6.13811276e-10 across all analog corners at five normalized angular frequencies; same component assumptions, independent solve. Fixed sine fixtures, exact block partition equality, neutral bypass, latest-wins transition and relative Gain tested. Noise/impulse 70 cases (5 active modes x 2 rates x 7 pairs): output peak 1.11293221/1.11293173 for input <=.1, internal state peaks .482201755/.0873570815, worst SOS vs TPT ESR 5.45252739e-9; long silence decays. Note output peak > .1*10^(18/20); frequency magnitude bound is not a sample peak limiter. Transition fixture max adjacent step .00133905979, not proof of inaudibility. No exhaustive 9261² arbitrary-pair or listening qualification.

## CCES standalone benchmark

`bench.c` has standalone main, no board/audio/DMA initialization. Create separate ADSP-21489 Release executable with `design.c kernel.c bench.c` and include directory; define TS_TARGET_SHARC; math library and binary64-or-better double (DBL_MANT_DIG>=53, enforced by design.c), no fast-math, enough stack for bounded recursive Bernstein search (up to 40 levels). Do not link this into normal firmware. Use same compiler optimization/clock as production when comparing. Run from reset, wait until debugger-visible ts_bench_done==20, inspect ts_bench_results[20] (mode, algorithm, center/extreme capture, prep min/max/mean, 32-frame steady min/max/mean, transition max, rounded bound), ts_bench_timer_overhead, ts_bench_gain_max. Capture MAP and stack usage, CPU clock, compiler options. Timing on target uses repository precedent __builtin_emuclk(); unsigned wrap subtraction, no assumed clock. Host bench ran successfully, but clock() granularity/noise makes its isolated block numbers unsuitable for target estimates. Host sizeof config=120 bytes, instance=272 bytes (not SHARC words). If double precision unavailable or foreground design too costly, consider cached capture coefficients / precomputed model terms or moving preparation to MCU; this needs target measurement and explicit later protocol design.

## Real NAM validation (blocked)

- https://www.tone3000.com/tones/marshall-jcm800-2203-updated-2534 — fixed EQ and gain 0.5 increments, gain mod, A2-Full/Lite; exclude boost variants.
- https://www.tone3000.com/tones/marshall-jcm800-bass-series-1540 — exploratory EQ/gain groups; not exact 2203 circuit oracle.
- https://www.tone3000.com/tones/mark-iic-high-gain-86876 — single Mark documented setting; no controlled sweep.

Use paired identical DI and calibration, same capture architecture and sample rate, no boost changes, same master/presence/cab/load; compare uncorrected baseline, PRE and POST for each target via raw ESR, aligned spectral error and loudness-matched blind listening. For gain fit, scan dB offset on one common reference, evaluate held-out DI and target settings. `compare_wav.py` compares already rendered, aligned mono 48 kHz WAVs, without independent loudness normalization:

```sh
python compare_wav.py target.wav reference.wav pre.wav post.wav --skip 24000
python compare_wav.py target.wav gain-minus6.wav gain-zero.wav gain-plus6.wav
```

No real NAM capture files downloaded or processed; no matched Fender/Mark sets found yet. Keep third-party captures local, do not redistribute. No claims of actual SPICE, hardware, acoustic or capture validation. Next: target cycles and memory, real paired NAM captures/DI, fit Gain and joint headroom; refine transition/regularization if needed. Integration only after owner review.
