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

## Hardware results — 2026-12-31

Owner supplied dsp-opt-stage5.dat, fira-opt-stage2.dat, cp100fx_sharc_bench.map(4).xml and target saw probe expressions. Build under test: ec8bbf4 (as requested, not embedded build SHA). Main 7685 words, status 2, 71/71 cases, 426 phases, 129728 blocks; all flags, clips, nonfinite, over-budget, MODE1 and pace errors zero. 402 shared phases against Pass 3: 370 unchanged; 20 Chorus restored, 12 intentional saw changes. Against Pass 2 378/390 identical (only 12 saw phases differ). All 72 original Chorus phase hashes restored; candidate variants 6/7 vs 2/3: all 24 same-run phase hashes and peak bits identical. This establishes fixture parity, not exhaustive bit equivalence.

Dense worst variant mean/peak, percentages of 262144 CCLK (not combined-chain timing):

| Effect | Mono mean/peak % | Stereo mean/peak % | All-phase peak M/S % |
|---|---:|---:|---:|
| EQ | 1.3924/1.3924 | 2.9995/2.9995 | 1.7612/3.3798 |
| Master EQ | .8289/.8289 | 2.0107/2.0107 | 1.1856/2.3911 |
| Chorus (candidate replaces reference triple) | 4.3037/4.3041 | 4.7993/4.7997 | 4.6574/5.1052 |
| Flanger | 2.1702/2.1702 | 4.0092/4.0092 | 2.4754/4.3262 |
| Phaser | 1.9554/1.9554 | 3.7743/3.7743 | 2.4174/4.1660 |
| Tremolo | 2.2646/2.3075 | 4.0951/4.0962 | 2.6398/4.4380 |
| RF | 2.6559/2.7359 | 5.0165/5.1765 | 3.0323/5.4546 |
| Compressor | 2.3594/2.3594 | 2.6073/2.6073 | 2.7233/2.9388 |
| Gate | .8038/.8038 | — | .9014/— |
| NAM | 87.0728/87.0754 | — | 87.1361/— |
| IR (mono-to-stereo) | — | 1.3248/1.3248 | —/1.3248 |
| ER | — | 24.0276/25.6580 | —/49.0829 |
| Delay | — | 18.6857/21.0754 | —/42.1160 |

EQ paired/unrolled/direct staging combination regressed dense mono 3260→3650 (+11.96%) stereo 5887→7863 (+33.57%); Master mono 2260→2173 (-3.85%), stereo 3829→5271 (+37.66%). All hashes exact; reject as a combined candidate and isolate changes rather than retain slower hot path. No code change in this results commit.

Chorus candidate dense worst triple M 16307→11283 (6.221→4.304% DSP), S 17692→12582 (6.749→4.800%). All-phase peaks M 17267→12209 (6.587→4.657%), S 18368→13383 (7.007→5.105%). Reference restored versus Pass 2; 6/7 are diagnostic cases, not yet enabled in production. Proceed with promotion after review and further speed optimization; keep original mode identities. Other dense modes M 2.237–2.591%, S 2.708–3.672%.

Tremolo saw target probe status 2, 789504 points, max abs 2.98023e-7, max rel 3.51814e-6 (limits 1e-6 / 4e-6). Dense saw M 9341→5153 (3.563→1.966% DSP), linked S 11946→7535 (4.557→2.874%), true S 17546→8847 (6.693→3.375%). Numerical sampled gate passed; 12 expected changed phase hashes. No unexpected hashes outside saw. Other modes slightly slower; worst dense true-stereo sine 10738 (4.096%); setter max 801→1677 CCLK (0.306→0.640% equivalent block budget, foreground). Candidate remains TestBench-only; separately qualify production selection and further sine path. Do not equate sampled waveform error with a full audio listening test.

MAP SW16 65688 used / 26472 free of 92160 (71.276% used, 28.724% free), recovered 24516 short words relative to Pass 3. Other data regions unchanged (NAM pools full, internal DM32+heap full, block2 rest 15470 used/15762 free, SDRAM free 8375808 words). FIRA dump word-for-word identical to prior accepted corrected stage1, six cases 1632 blocks, no errors or misses. Sequential IR4096 + Hybrid1536 elapsed mean/peak 47.7390/47.7394% of block period (not CPU occupation). No live contention qualification.

Historical excluded Spring (Pass 3, reference math/no optimization), dense mean/peak M/S: Parametric 4.2777/4.2778% / 4.3486/4.3488%; Hybrid1536 CPU 22.5851/22.5853% / 22.6561/22.6563%. All-phase peaks Parametric 6.1008/6.6429%, Hybrid1536 24.4083/24.9508%. Hybrid FIRA still pending. Do not mix with standalone earlier fixtures.

Branch audit: dev 9123ea4 already contains the accepted standalone Reverb/Spring algorithms (bf4264a); feature/reverb-legacy-opt has 2 unique commits (reverb_fast.h, steady path and independent FIRA64 test), not integrated in native branch. Keep for later migration. All 12 Spring module/geometry test blobs from feature/spring-fira-integration match native branch, which supersedes that staging branch; preserve until native integration or archive. No branches deleted.
