# Relative NAM Tone Stack — investigation 1

Standalone host research only. Run `node research.js` (no dependencies). The numerical implementation is JavaScript, not a production DSP kernel. Parameters are integer 0..20 (display /2), default reference 10,10,10. Default mode None; Linear Pre/Post and the NAM wrapper are outside this first circuit experiment. No metadata parsing, presence or depth.

## Circuit model

Sources:
- https://www.pedalboard.org/images/archiv/vintage_amps/Marshall-JCM800-Lead-Mstvol-100W-2203_%28schematics%29.pdf (2203 STD, C10/11/12, VR3/4/5)
- https://schematicheaven.net/fenderamps/twin_reverb_ab763_schem.pdf and https://bench.swellamps.com/filters/fender-ab763/ (Blackface TMB; 120 pF is bright capacitor, not the 250 pF treble capacitor)
- https://cdn.imagearchive.com/boogieforum/data/attach/6/6870-Mark-IIC-Schematic-FINAL-1-.pdf (community traced IIC+, C3/4/5, R5, 250k/250k/10k controls; switches fixed off)
- https://faustlibraries.grame.fr/libs/tonestacks/ (prior art only, not copied)

Marshall has split middle track; Fender and Mark use a rheostat. Source impedances 1k/40k/45k and 1M load are approximations, not measured. Mark's optional 100k series resistor and volume bright cap excluded. Pot audio taper approximated by p^2.5, linear where indicated (Mark taper assumed); endpoints use 1 ohm. Actual taper and source/load to be verified. No tube simulation. Independent nodal oracle uses a complex frequency-domain solve represented as a real block system.

## Method

Let G be the resistor conductance matrix, E capacitor incidence, C diagonal capacitance, and v=G^-1(b*x-E*i). Capacitor voltages e=E^T*v, i=s*C*e. Then M=E^T G^-1 E C, u=E^T G^-1 b, and H=-s*o^T G^-1 E C (I+s*M)^-1 u (DC is zero). The cubic denominator is det(I+s*M); adjugate gives a quadratic numerator after factoring s. The common DC zero cancels analytically in the ratio. Work in q=s/1000 for conditioning.

Relative cascade uses three sections: target numerator/reference numerator; paired two RC poles; remaining one RC pole. Compare float-rounded SOS coefficients and trapezoidal state-variable integrators (TPT). Both use the same analog section factors. This is a fixed-parameter experiment only; no smoothing or concurrent parameter publishing. Float32 sample simulation rounds elementary operations, not a SHARC cycle model. TPT prototype computes divisions in tick; these must be hoisted to prepare in a production kernel. No actual SPICE, CCES, target timing, or listening claim. The 81-bin frequency grid is not a continuous bound. Inverse stability checked for center reference on all target points and selected extreme pairs, not all possible rounded SOS pairings. Magnitude only, no phase/time-varying qualification.

## Experimental boost guard

The product of exact per-section peak magnitudes provides a conservative continuous-frequency fallback for the ideal cascade. Tighten this bound on the full cascade: multiply the magnitude-squared polynomials, transform x=w^2=t/(1-t) to Bernstein coefficients, and use rational Bernstein coefficient ratios with positive denominator coefficients as upper bounds. Subdivide by de Casteljau until the bound is within 1e-5 relative of evaluated lower bound, or use the conservative fallback. A 1e-6 amplitude margin is added to the tight bound. This is a numerical ideal-model bound, not a formal interval-arithmetic proof. Blend with unity: Hsafe = (1-alpha)+alpha*Hrelative, alpha = min(1,(10^(18/20)-1)/(bound-1)) when bound exceeds the limit. The triangle inequality bounds the ideal response by +18 dB; this is a conservative global mix, not frequency-selective regularization or an audio peak limiter. Large boosts can therefore reduce intended correction across all frequencies. Tested bound against all center-reference frequency grids and applied to selected center-worst and global-worst reference/target pairs. GuardedCenter reports the number of center-reference targets affected, including DC and Nyquist. Floating-point errors and internal headroom still need qualification. Scale the cascade input by alpha in production rather than amplifying first. At equal settings or None, use exact bypass. No dynamic transitions implemented.

## Gain

Candidate dB/unit slopes 1.2, 1.8 and 2.4; delta in displayed units, clamp candidate +/-12 dB; gain = 10^(clamp(delta*slope)/20). Unity at equality, independent of tone stack mode. Final slope must be fitted to real captures. Do not normalize wet audio independently for objective comparisons.

## Real NAM validation candidates (not downloaded or processed)

- https://www.tone3000.com/tones/marshall-jcm800-bass-series-1540 — multiple gain/EQ groups; exact BMT settings not all documented.
- https://www.tone3000.com/tones/marshall-jcm800-2203-updated-2534 — fixed EQ and gain in 0.5 increments; amplifier has gain mod; useful for gain fit.
- https://www.tone3000.com/tones/mark-iic-high-gain-86876 — single documented Mark setting, not a controlled EQ sweep.

Use paired identical DI and calibration, same capture architecture and sample rate, no boost changes, same master/presence/cab/load; compare uncorrected baseline, PRE and POST for each target via raw ESR, aligned spectral error and loudness-matched blind listening. For gain fit, scan dB offset on one common reference, evaluate held-out DI and target settings. Do not claim real capture comparison without actual files.

## Results

See results.json for the executed V8 host run. Values in dB except peakOut (amplitude), p positions are integers 0..20. allReferencePeak is the maximum across all min/max settings at each sampled frequency, not just center; this exposes the need for regularization. Next: continuous/denser verification of the guard, C mono kernels with prepared coefficients and transition tests; obtain matched captures and fit gain, then target measurement. No integration.

## Portable C99 processing experiment

`kernel.c` implements caller-owned mono SOS/TPT prepared snapshots and state, with no division, allocation, or transcendental functions in the audio loop. It accepts analog section coefficients and alpha from the JS design oracle; the circuit solver and guard are NOT yet ported to C. Gain law is independently configurable and prepared outside processing. Alpha=0 is exact dry bypass; caller must select it for None/equal settings and reset before re-enable. No smoothing, preset, concurrency or control parser.

Verified locally with the exact source blob `f5ca4246f47594bd105edf20957560314aeffb2b`:

```sh
cc -std=c99 -O2 -Wall -Wextra -Werror -pedantic -ffp-contract=off -fno-fast-math -DTS_TEST kernel.c -lm -o test
./test
cc -std=c99 -O1 -g -Wall -Wextra -Werror -pedantic -ffp-contract=off -fno-fast-math -fsanitize=address,undefined -fno-omit-frame-pointer -fno-pie -no-pie -DTS_TEST kernel.c -lm -o test-sanitize
./test-sanitize
```

Both runs: SOS max sine error 0.000134526105 dB; TPT 8.26042241e-07 dB; exact partition invariance (1 vs 32 samples), exact dry bypass, finite sample outputs and gain sanity checks. Test fixture is Mark B/M/T 2/6/8 against capture 5/5/5, four sine frequencies. This does not qualify every C configuration or parameter transition. No target build or cycle measurement. The current kernel is intentionally unoptimized, including generic SOS first-order processing.

## Capture comparison tool

`compare_wav.py` (Python 3, numpy, scipy) compares already rendered, sample-aligned mono 48 kHz WAVs, without independent loudness normalization:

```sh
python compare_wav.py target.wav reference.wav pre.wav post.wav --skip 24000
python compare_wav.py target.wav gain-minus6.wav gain-zero.wav gain-plus6.wav
```

Reports raw ESR, RMS level error, and Welch spectral RMSE over 40 Hz–10 kHz excluding bins more than 60 dB below the target peak. The script does not perform NAM inference, alignment, calibration, or generate corrected audio; those steps must use identical rendering conditions. Select slope by minimizing aggregate held-out error, not by normalizing the output. Verified with synthetic 250 Hz sine float WAVs: identical ESR=0 and spectral/level error=0; half-amplitude ESR=0.25, level=-6.0206 dB, spectral RMSE=6.0206 dB. No real capture results yet.

The JCM800 2203 Jesco series has A2-Full and A2-Lite versions with fixed documented BMT/master/presence, 11.4 dBu input calibration and gain increments of 0.5. Exclude SD1 captures. The Bass Series is a different circuit, useful only as exploratory PRE/POST or EQ evidence, not as the 2203 oracle. Obtain matched Fender/Mark captures with fixed switches and known controls; TONE3000 download requires authorized access, and the T3K license restricts redistribution of model files. Keep those files local and out of the repository.
