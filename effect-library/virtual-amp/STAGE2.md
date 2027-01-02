# Stage 2 — lookup-table sizing and physical validity

Run `node experiments.mjs` to reproduce `results-stage2.json`. Executed in V8 against the committed stage-1 reference. Five circuit configurations, nominal DEV_BOARD rate 48828.125 and 4x internal rate, ~48 ms/case with four amplitude segments; direct double reference vs linear and cubic Hermite float32 coefficient tables with uniform knots. The 4x test evaluates at the higher rate directly; it does not implement oversampling resampling filters. Error is relative to the same model, not to measured hardware. CPU/PM/DM are not measured.

| LUT | Step V | Bytes (two curves) | Worst relative RMS | Peak output error V | Out-of-domain lookups | Failures |
|---|---:|---:|---:|---:|---:|---:|
| linear | 0.25 | 1032 | 1.593e-2 | 4.508e+0 | 0 | 0 |
| linear | 0.125 | 2056 | 4.328e-3 | 1.252e+0 | 0 | 0 |
| linear | 0.0625 | 4104 | 1.103e-3 | 3.184e-1 | 0 | 0 |
| linear | 0.03125 | 8200 | 2.686e-4 | 8.590e-2 | 0 | 0 |
| hermite | 0.25 | 2064 | 6.497e-4 | 2.766e-1 | 0 | 0 |
| hermite | 0.125 | 4112 | 6.095e-5 | 3.072e-2 | 0 | 0 |
| hermite | 0.0625 | 8208 | 3.657e-6 | 2.227e-3 | 0 | 0 |
| hermite | 0.03125 | 16400 | 2.230e-7 | 1.202e-4 | 0 | 0 |

Do not pick a size by RMS alone: inspect harmonic spectra, aliasing, derivative continuity, numerical tails, worst-case cycle/PM, and bounded Newton convergence. Exact reference iteration histograms in JSON are for tight 1e-10 V tolerance, not production timing.

## Physical model limitations

Stage-1 negative Ia samples are not hidden: the magnitude in the additional normal-circuit stress study was at most 8.0250e-8 A, consistent with the Ig0 offset near cutoff. This is not a large negative-current overload in those tests. A separate static sweep and low-source-impedance DC test deliberately exercise low anode voltage; the original model lacks a proper low-Vak knee, as authors note. Compare with Koren 12AX7 plate law from [Improved vacuum tube models for SPICE](https://www.normankoren.com/Audio/Tubemodspice_article.html) (MU=100, EX=1.4, KG1=1060, KP=600, KVB=300). Koren is only a static plate-current comparator here, not a complete grid-current model or validated truth. Do not silently clamp Ia or declare the original model valid outside the fitted range.

Independent ngspice netlists in `reference/spice/` use a B-source model and explicit capacitors, with no reuse of the 2x2 nodal solver. They are prepared but UNRUN: ngspice not installed in the current environment. In that directory run `ngspice -b clean.cir` etc. Export time-domain node voltages; next compare after time alignment/high-rate interpolation and DC checks. Files use a 4 V 500 Hz sine (not the LUT experiment's two-tone waveform). Need run and validate before claiming SPICE parity.

Next: validate ngspice output, characterize physical alternatives with measured plate/grid curves (including low Vak), choose candidate LUT size after harmonic tests, implement C99 float32 bounded solver and target bench.
