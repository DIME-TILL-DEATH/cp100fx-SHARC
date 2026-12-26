# MONO Reverb Default — stage7F

> Historical MONO firmware research, not a current implementation guide. Old research source paths, scripts, build commands and test results below describe the original investigation only; those files are not retained in dev. Maintained code and runnable tests: [effect-library](../../sharc-cces/effect-library/README.md). Current decisions: [library-decisions.md](library-decisions.md). Numerical estimates are not target measurements.

Pinned original LDR blob 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6. This is the separate type0 network, not U2 early1 or the common mode1..6 rotating ring. See [Reverb overview](reverb-reconstruction.md). Original sample window starts **12AD26** (not approximate12AD27) after wrapper prepares F4, ends at12AF03 exclusive, including alternate branches12B08A..12B17E. Nominal24k foreground.

## Allocations and live state

| Group | DM range | Layout |
|---|---|---|
| A comb lines |78668C..7BE9DB|8 * 0x706A (28778) float words|
| B comb lines |7BE9DC..7F6D2B|8 * 0x706A|
| A diffusion lines |7F6D2C..800803|4 * 0x26B6 (9910)|
| B diffusion lines |800804..80A2DB|4 * 0x26B6|
| short input delay |80A2F6..80A3F5|256 float words|

Main allocation539728 words (2158912 bytes = approximately2.06MiB). Clear helper12AACE initializes 0x706A0 words at78668C, then0x135B0 words at7F6D2C. Core advances I4 by fixed0x706A between comb lines and0x26B6 between diffusion lines. Each line uses independent active length/index, not the physical maximum stride. Separate common-mode ring80A412..83A411 remains768KiB; no production allocation decision.

| DM | Role |
|---|---|
|C00CC..C00DB|16 feedback gains, A then B|
|C00DC..C00EB|16 feedback lowpass histories|
|C00FC..C010B|16 comb lengths|
|C010C..C0113|8 diffusion lengths|
|C0114..C0123|16 comb positions|
|C0124..C012B|8 diffusion positions|
|C012C|phase increment, initialized37FBA882|
|80A2EE|damping d|
|80A3F6|phase|
|80A3FB|short delay cursor|
|78266F|alternate feedback selector (initialized zero)|
|C00C8/C00C9|core output A/B|

80A3F8/F9/FA and C012D also store intermediate folded phase/index/fraction values; C00CA overwritten with second interpolated input. These observed scratch/debug stores are not exposed in semantic C state; no full xref proof of external consumption.

## Input and network

At12AD26..12AD7C phase increments and resets to0 only above1. Fold p=min(phase,1-phase), p in[0,.5]. Write F4 input to short[cursor]. A input = linear interpolation at (cursor+255*p) modulo256. At12AE27..12AE60 B input uses complementary offset255*(.5-p). Each interpolation uses adjacent masked indices and fractional part. Actual pointer temporarily reloads256 at zero, then decrements after B; net cursor=(cursor-1)&255. No sine table here: 80A2F6 is a writable short input delay, correcting earlier LUT hypothesis. Both channels receive delayed samples from same buffer.

Normal branch12AD95..12ADDE and12AE73..12AEB8: eight independent comb lines per bank, read y at active position; accumulate all eight old y into a. For each:
```
h = (1-d)*(g*y) + d*h_prev;
ring[pos] = h + modulated_input;
pos = (pos+1 == active_length) ? 0 : pos+1;
```
Alternate nonzero DM78266F branches from12AD8C and12AE67 to12B103 and12B08A; same network except **g = -1**, independent of per-line gains. Histories and writes differ, current sum of old y unchanged. Do not silently normalize/fix this explicitly selected behavior; owner correction applies only to Delay HPF/LPF. Exact producer or user-facing meaning of flag remains open: one direct read12AD80, no direct absolute write found, potential indirect setter/startup. Both zero and one tested.

Four all-pass sections per output at12ADDF..12AE26 and12AEB9..12AEFB, fixed g=.7: read y at active index, u=a+g*y, write u, a=y-g*u, increment/wrap individual index. Output a stored C00C8/C00C9. Actual arithmetic uses parallel old operands. No extra scaling inside tested window; wrapper12AF03 onward applies80A2F2,78266B/6C. Physical A/B labeling not inferred.

## Coefficient generation: unresolved boundary

12ABA6..12AC87 rebuilds line lengths/gains from initialized base table DM782670..78267B, Fs state782668=24000, scale80A2ED and time80A2DE. Exact integer tables: comb {1116,1188,1277,1356,1422,1491,1557,1617}, diffusion {225,341,441,556}. Two channels' derived lengths are not assumed identical; original uses parallel DM/PM table operations and separate loops15+first and7+first. Literal1/48000 at12ABB5 and48000 at12ABC2; also .2,23 and10 in initializer. Size setter12B24B ->12AC88 uses int(24+80*sqrt(v/127)) then scale transform with legacy math helper124BC1; exact scale and line/gain conversion not yet verified. Time12AAEC updates80A2DE and16 gain entries using legacy exp/pow paths. Damping12AB60 includes split around64 and stores80A2EE. Keep these functions explicitly unresolved: C core accepts already-computed lengths/gains/damping, not a fully initialized MCU-facing module. The alternate flag semantics, extra Reverb cases11/12, mode and reset sequencing remain open.

## Verification

verify_reverb_default.mjs (historical reference; not retained in dev: `../../sharc-cces/tests/legacy/verify_reverb_default.mjs`) extends actual restricted VISA interpretation with fixed I4 address modifications, 8-bit FEXT, PM DAG MODIFY, branch range and tracing options. Synthetic M13=0,M14=1,M15=-1, F4 input and R15=0. Tests twelve states: both flags, six seeds, varied gains, damping0..1, cursor0/255 and phase reset, independent positions at wrap. Explicit lengths100+9*i and25+5*i intentionally synthetic, not claimed actual preset values. Independent mathematical model compares both outputs, every main allocation cell (539728), all 256 short delay cells, all16 histories, all24 active indices, cursor and phase. Original window 383 instructions (normal fixture),340 alternate. Results:
```text
runs 12
maxOut 2.9333591278213333e-8
maxMem 5.960464477539063e-8
maxHist 2.9802322387695312e-8
maxShort 0
```
Also executes 1024 sequential ticks for each flag with original memory retained, short cursor starts0 and phase.99999, original core performs advance itself. Uses deterministic nonzero ring/input, same explicit lengths and synthetic gains. Produces sums/energy of outputs and final ring, endpoint outputs, phase and cursor. JS execution completed on pinned LDR. Previous six-mode verifier rerun after interpreter extension, all640 layouts/61440 comparisons,896 Spring controls,66 states,22 Plate probes still PASS. Node CLI wrappers not separately executed here. Reproduce:
```sh
node sharc-cces/tests/legacy/verify_reverb_default.mjs ../pangaea_cp100fx/src/application/Pangaea_CP100FX_1.ldr
```

legacy_reverb_default.h (historical reference; not retained in dev: `../../sharc-cces/source/legacy_modules/legacy_reverb_default.h`) independently authored C semantic core with explicit valid length/gain controls, short delay, history, both banks, both routes. Call validation before use; no dynamic mutation or real-time integration. Host test (historical reference; not retained in dev: `../../sharc-cces/tests/test_legacy_reverb_default.c`) GCC C99 -O2 -Wall -Wextra -Werror -ffp-contract=off, separately -O1 -g ASan+UBSan, both executed:
```text
Default flag0 synthetic impulse peak 0.068328358 energy 0.18073327
Default flag1 synthetic impulse peak 0.07852944 energy 3.4033401
PASS 2290616 checks, max fixture out 0 state 0, sequence aggregate 0
```
Two full-ring single-tick fixtures with all touched cells/histories, two1024-tick sequential aggregate/endpoint comparisons, two65536-tick synthetic impulse tests. Exact equality for tested C fixture and metrics as printed, not universal bit equivalence or 40-bit target parity. Synthetic impulse tests verify finite output/state and nonzero energy, not actual preset decay or full original impulse parity. Tested header blob8102c385595ef7e504169a60d4eb4a47592678f6, test98a0a0992b9f595e7b87f81be10acd2f6375e5e2. No CCES/board test. All seven C cores now exist; complete Default coefficient initialization and shared wrapper remain next.

Stage7H: [Delay/Reverb half-rate runtime and control completion](time-runtime.md). Default negative gain and exact line layout, Delay phase/hold and compensated D2, ordinary/override wet and Tails transitions, isolated combined C runtime. Reduced original-window checks and host PASS461249. Tail wire0=On; nonzero=Off. Original 48k return/send, final mix, full command adapter and target precision remain open.
