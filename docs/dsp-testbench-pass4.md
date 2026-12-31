# Pass 4 — compact EQ, Chorus, Tremolo candidate (2026-12-31)

Working branch feature/native-dsp-effects. Hardware baseline [Pass 3](dsp-testbench-pass3.md), old accepted triple path Pass 2. Existing full profile occupied 90204/92160 SW16 words (97.88%); only 1956 remained. Owner approved temporarily excluding Reverb, keeping Delay and other effects. Active TestBench now excludes Spring and legacy reverb source files, not just runtime invocation. Full host 89-case harness and independent spatial tests remain. Historical results, including new Spring references, in [reverb.md](reverb.md). No Reverb math changes.

## EQ and Master EQ

- Explicit fixed 5/3 section cascade, no per-section loop counter; stereo paired primitive shares coefficient loads across independent L/R histories without changing grouping/order within either channel. No SIMD/MODE1 changes or alignment assumptions.
- Read dry directly from caller input to scratch; remove initial block copy. Publish only after finite output validation; keep unchanged-on-fault contract and dry suffix if fade finishes mid-block. Preserve exact dry+(wet-dry)*mix and enable laws.
- Existing host frozen wrapper parity, partial block fade, two-instance isolation and fault tests passed. Target hash and timing still required.

## Chorus

- Pass 3 changed 20/390 original phase hashes, isolated to variants 2/3. Restore complete Pass 2 separate legacy triple-tap processing path for these variants, not just sum order. Keep other four optimized modes. Target float32 parity is not yet demonstrated after code changes.
- Bench-only probe variants 6/7 use same controls/fixtures as 2/3 respectively, mono/stereo. Batch three normalized LFO lookups from the existing 1025-word table in one call; round individual tap and sum intermediates through volatile float storage to test whether call-boundary precision caused the previous mismatch. No new table, no production/menu variant. Compare all 24 same-run phase hash/peak/call records before accepting. If hashes differ, investigate target arithmetic; do not declare accepted.
- Added long host mode tests including populated ring and all six modes. Same-run host pair equality checked for both channels.

## Tremolo

- Finite gain saturation replaces fminf/fmaxf calls with comparisons, maintaining .01/sample law; sine and square keep original math. Exact path default for Debug/Release/SDRAM.
- `CP100FX_TREMOLO_FAST_SAW=1` TestBench-only. x=m*2^-k, m in [1,2), k=1..24. Degree-9 Taylor about 1.5 for m^e; unchanged shaping exponent e, 10 polynomial coefficients + 25 scale factors + exponent (36 float words). Prepare on shaping change in foreground control snapshot, not ISR. Published live and two snapshots add 108 words per instance; no dynamic allocation/global mutable table. Exact endpoints and libm fallback outside the normalized range, clamp to [0,1]. No algorithm acceptance based only on approximate speed.
- Host normal/word-address/UBSan tests (CI 52953745185) all passed: 12,585,984 points across all 128 control values and 24 exponent bins, max absolute error 3.57627869e-7, max relative 1.68947975e-6. Acceptance limits 1e-6 absolute / 4e-6 relative; full-depth smoothing and full-scale module/oracle transition tolerance 2e-6. Exact build still asserts exact sample equality. Host candidate context increased by 432 octets for both mono and stereo (=108 normal words). Target memory and setter cost must be measured.
- Target waveform probe after benchmark (not timed) 789,504 points across every shaping value, against target powf. Independent status 2 passed / 3 fail, max abs/rel. Saw phase hashes may intentionally change; other changes require investigation. This is sampled numerical qualification, not proof over every possible IEEE input or listening acceptance.

## Hardware export

Refresh, Clean/Build and run checked-in TestBench. 71 target rows: original 65 + two Delay + four Chorus candidates. 17+108*71 = **7685 words**. FIRA report unchanged **118 words**. Count from actual variables if partial. Wait for g_dsp_bench_status 2/3 before suspend (both probes run before final publication). Record g_tremolo_saw_probe_status, g_tremolo_saw_probe_points, g_tremolo_saw_probe_max_abs, g_tremolo_saw_probe_max_rel. Main and FIRA statuses remain independent. Export MAP. Decoder reports candidate/reference same-run pairs and cross-build `--common-cases` comparisons, cycles and percentages of full 262144 CCLK budget.

No target timings claimed. Previous measured dense peak (M/S), for reference:

| Effect | Cycles M/S | DSP % M/S |
|---|---:|---:|
| EQ | 3260 / 5887 | 1.24 / 2.25 |
| Master EQ | 2260 / 3829 | .86 / 1.46 |
| Chorus (unaccepted triple) | 12735 / 14068 | 4.86 / 5.37 |
| Tremolo saw | 9341 / 17546 | 3.56 / 6.69 |

Reverb comparisons during exclusion use historical Pass 3 measured values, explicitly marked as such, including Parametric Spring (dense M/S 4.28/4.35% peak; reference, no optimization) and Hybrid1536 CPU (22.58/22.66% peak; reference math, future FIRA integration). FIRA offload CPU remains unmeasured. No claim that paired FIR schedule is qualified with live NAM.
