# MONO Reverb — stage 7B, mode and network evidence

> Historical MONO firmware research, not a current implementation guide. Old research source paths, scripts, build commands and test results below describe the original investigation only; those files are not retained in dev. Maintained code and runnable tests: [effect-library](../../sharc-cces/effect-library/README.md). Current decisions: [library-decisions.md](library-decisions.md). Numerical estimates are not target measurements.

Original STM32 LDR blob 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6. Comparison source: [Ultima U2 pinned d5828215](https://github.com/DIME-TILL-DEATH/ultima_u2_src/tree/d5828215fdbca7ad89335309e34c4568112802b3). All addresses hexadecimal SW (instruction) or DM (word data). Foreground processing nominal 24 kHz. This is a static reconstruction checkpoint, not a complete Reverb port or target test.

## Dispatch and allocation

Type DM782669, wrapper SW12ACB7. At 12AD1A the type is loaded; zero continues into the dedicated Default network, nonzero branches to 12B17F and dispatch12B4B3. Setup dispatch12B42B. Initialized tables:

| Type | Setup slot DM / target SW | Setup routine | Runtime slot DM / target SW | Core |
|---|---|---|---|---|
|0 Default|separate|12AACE clear / default coefficient helpers|separate|12AD27 onward|
|1 Hall|80A405 / 12B46D|1284B8|80A40B / 12B4C6|1286BC|
|2 Room|80A406 / 12B47E|12BF50|80A40C / 12B4FB|12C133|
|3 Plate|80A407 / 12B48F|12A290|80A40D / 12B505|12A462|
|4 Spring|80A408 / 12B477|no mode-specific setup call in this slot|80A40E / 12B50F|12CB10|
|5 Gate|80A409 / 12B4A0|12B523|80A40F / 12B519|12B731|
|6 Reverse|80A40A / 12B4A0|12B523|80A410 / 12B519|12B731|

12B419 clear loop raw starts 0F14 0080 A412 0F02 0003 0000 0D02 0000 0003 9980: ring DM80A412..83A411, 0x30000=196608 float words (768 KiB). Cursor DM83A478, reload 0x30000 and decrement at 12B4DC..12B4F7; phase DM83A412 is updated by C012C in 12B4CC..12B4DB (comparison with 2.0; exact phase folding not fully checked). Do not substitute U2 buffer sizes/rate.

Pre-delay ring DM78268A..786689 (0x4000 words), cursor78668A, delay78668B. Wrapper 12ACF0..12AD09 masks an index to 14 bits, reloads cursor 0x4000. Setter 12B3C8..12B3D5 contains 43010000 (129.0) and stores integer to78668B. At 24k, 129*v samples =5.375*v ms (0..682.625 ms for v=0..127). Exact read/write alignment at zero delay still to compare.

## Mode-specific layout

Hall and Plate use identical 15 base lengths:
214,342,105,644,4715,1246,3449,2360,2326,711,3976,1256,3429,1571,2442 (BD6F6/E48F8).
Room and Gate/Reverse:
191,304,93,573,4191,1107,3057,2098,2068,632,3534,1116,3048,1397,2171 (E4928/E4968).
See [cross-reference](ultima-cross-reference.md) for all 18 exact integer-array matches. Scaled plan DM83A418, left/right output tap arrays83A428/83A43C, injection shifts83A450, segment state83A458..83A475, modulation offsets83A476/77. Setup paths show Hall 14-loop + prefetched first (128530), Room 19 outputs and 15-plan guard (12BFA2), Plate 15-plan and 11-output guard (12A2E2), Gate/Reverse 14+first (12B59D), eight conditional shifts (12B5D5..12B603). Candidate semantic layout from U2 is start=13; end=start+trunc(base*size); next=end+1, 15 consecutive segments (three initial all-passes, two modulated sections and ten delay segments). CP initial 13/14 and cumulative address updates support this; exact per-segment DM ordering not fully traced.

Hall, Plate and Gate/Reverse modulation offsets 195*size and 228*size (43430000/43640000); Room 159/189 (431F0000/433D0000). Plate single injection shift1953*size (44F42000 at12A32C). Type6 selects E4958 shift table (29,2277,4277,6900,402,1277,3277,6000); type5 E4960 (290,2277,4277,6900,302,2077,4077,6400). Gate/Reverse clear modulation width in setup12B4AB. Hall 15 output taps/channel, Room19, Plate11. No assertion of identical output impulse response.

## Runtime network cross-reference — additional static comparison

Comparison executed against actual initialized SW words: for each U2 mode extract distinct magnitudes of nonzero, nonunit decimal literal coefficients on RAP/RZP/WZP/WAP/RCP/WCP/WBPC/WBP/RAPB/WAPC/WZPB/WZPC source lines; convert to float32, search matching sign-masked 32-bit immediate following 0F00..0F0F within the corresponding CP handler span. This intentionally does NOT check signs, order, computed coefficients, nonliteral coefficients or full instruction boundaries. Results:

| Mode | Distinct matched/total | Representative CP SW / value |
|---|---:|---|
|Hall|11/11|12874D 73/127; 128765 126/127; 128772 125/127; 12887F 46/127; 128885 56/127; 128C69 64/127; 128CC0 48/127; 128E42 49/127|
|Room|15/15|12C221 86/127; 12C2C4 33/127; 12C2CA 43/127; 12C665 82/127; 12C9F3 44/127|
|Plate|9/9|12A4D5/4EB/4F6 common initial coefficients; 12A5AC and 12A743 115/127|
|Gate/Reverse|20/20|12B77B 86/127; 12B77E 80/127; 12B8AF 12/127; 12BA49 140/127; 12BA73 120/127; 12BBEA 1.504; 12BBE7 121/127|
|Spring|17/18|12CBAA 7/127; 12CC11 91/127; 12CC5C 108/127; 12CD42 124/127; 12CEB9 1/127; 12CFFB 90/127|

Total 72/73; Spring 44/127 (0.3464567065) not found by this literal search; might be synthesized or genuinely different. Not a proof of absence. Counts are per-mode unique magnitudes, not independent samples or audio comparisons.

Source-assisted network guide: Hall common input shaping, three all-pass diffusers, two modulated all-passes and distributed delay/injection branches, 15 weighted outputs/channel; Room uses 19 outputs and distinct returns; Plate shares Hall lengths but single injection shift and 11 outputs; Gate/Reverse same processing entry with mode-specific injection tables; Spring fixed delay offsets and seven time-dependent coefficients. These are guides for tracing operand-by-operand, NOT transcriptions of all CP kernels. Preserve original accumulator order, memory writes, signs and fractional phase behavior.

## Default differs from U2 early1

CP type0 core 12AD27..12AF2A has its own phase80A3F6, modulation step C012C, table80A2F6, interpolated phase region12AD4A..12AD7A and state80A3F8/F9/FA/FB. Two groups of 7 and 3 hardware-loop iterations: 12ADAD→12ADD0 (7),12AE04→12AE24 (3),12AE89→12AEAB (7),12AEDC→12AEF9 (3). Coefficient/address groups C00CC/C00D4/C00DC/C00E4/C00EC/C00FC/C0104/C010C/C0114/C011C/C0124/C0128. Memory anchors78668C,7F6D2C,7BE9DC,800804. 12AACE clears 0x706A0 words at78668C, then0x135B0 at7F6D2C (contiguous to80A2DC). Distinct from ER 30-tap core12764F. Do not copy U2 early1 as CP Default.

## Control refinements and open items

- Size80A404 = 0.3+5.7*(v/127)^2 (12B2B7). Setup12B42B obtains 1e-5/size and doubles to80A3FE; 80A3FF=255*size. Separate Default size path12B24B→12AC88 uses int(24+80*sqrt(v/127)); coefficient conversion beyond this remains open.
- Time12B20E→12AAEC (Default helper), stores sqrt(v/127) to80A400 at12B236, calls Spring helper12CAA7. Damping paired normalized weights at80A402/403 (complement / direct); extra Default damping conversion12AB60 remains to trace.
- Spring helper12CAA7..12CB0F writes BD7F6..BD7FC. U2 seven candidate equations in order: (127-v)/127^2+1/127; 21*v/127^2+71/127; 19*v/127^2+75/127; 20*v/127^2+76/127; 17*v/127^2+83/127; 16*v/127^2+87/127; 13*v/127^2+95/127. CP literal fingerprints support these; complete operand and parallel-store tracing still required. No claim exact conversion arithmetic.
- Diffusion .7*(1-v/127), Detune phase step 1e-7 + v*3.937007875e-7 (12B395..12B3AC). Extra Reverb cases11/12 still open.
- Next: reconstruct separate per-mode kernels with restricted instruction comparison where feasible; trace Default coefficient generation and exact damping/time behavior; validate full ring wrap, sign/order and IRs. No C port, new host test, full interpreter comparison, CCES or hardware result in this checkpoint.


## Stage7D — six mode kernels compared with original VISA windows

Original MONO LDR Git blob 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6. Executable mathematical network references for types 1..6 and the original instruction-window comparison are in verify_reverb.mjs (historical reference; not retained in dev: `../../sharc-cces/tests/legacy/verify_reverb.mjs`), using visa_window.mjs (historical reference; not retained in dev: `../../sharc-cces/tests/legacy/visa_window.mjs`). These independently evaluate the recovered network and the initialized original instruction parcels, compare both output samples and every cell of the original rotating ring after one tick. This is stronger evidence than literal/table fingerprints, but NOT full LDR execution, CCES simulation, hardware verification, or a compiled C port.

### Layout and controls

For Hall/Room/Plate/Gate/Reverse, execute the original layout windows at1284B8..1286AD, 12BF50..12C122, 12A290..12A451, 12B523..12B71E respectively (end exclusive). Supply explicit float32 size factor 0.3+5.7*(v/127)^2 in F4, not the original size setter. All128 control values for each of five modes, 640 runs and **61440 exact integer-word comparisons**: all96 words DM83A418..83A477 including untouched padding seeded with sentinel. Layout steps 471/623/535/524/524 respectively. Active delay lengths and tap tables from original initialized DM; integer conversion truncates float32 products. First segment begins at13, each end=start+length, following segment begins at end+1. DM83A458..83A475 are successive end/next-start pairs. The last injection base is the next start after segment14. Hall/Plate/Gate/Reverse mod offsets195/228 times scale; Room159/189. Gate and Reverse use distinct 8-entry injection shift tables. Plate has one active shift1953*scale.

Spring Time helper12CAA7..12CB07 (end exclusive) independently interpreted for128 wire values and compared with all seven equations in preceding section: **896 coefficient comparisons**, maximum abs error6.424988241438001e-8. These equations are now verified for the tested float32 domain. The full Reverb size/time/damping setter path and Default-specific transforms are not part of this test.

### Original processing windows and results

| Type | Mode | SW start..exclusive end | Instructions in fixture | States | Max abs output error | Max abs ring error |
|---:|---|---|---:|---:|---:|---:|
|1|Hall|1286BC..128E56|787|11|9.758923935621056e-8|4.0978193283081055e-7|
|2|Room|12C133..12CA62|934|11|1.1341048322677239e-7|3.725290298461914e-7|
|3|Plate|12A462..12AA2F|602|11|7.168705451476853e-8|4.0978193283081055e-7|
|4|Spring|12CB10..12D0D5|617|11|2.3301746199244633e-7|4.76837158203125e-7|
|5|Gate|12B731..12BF2F|757|11|1.5432431865747276e-7|2.384185791015625e-7|
|6|Reverse|12B731..12BF2F|761|11|1.5432431865747276e-7|2.384185791015625e-7|

Total66 synthetic single-tick states. Each comparison covers both outputs and all196608 float words (768 KiB) in DM80A412..83A411, including untouched cells. Test varies initial ring signal, cursor including wrap, size factor and phase, with explicit controls. Core F4 input; phase DM83A412 (outside ring), cursor83A478, output A/B C00C8/C00C9, Time80A400, Diffusion80A401, damping pair80A402/403, modulation width80A3FF. A/B names do not assert physical channel labeling. Gate/Reverse width zero as in original mode setup. Independent network includes three diffusers, modulated fractional reads, damping/return paths and output weights; Spring fixed offset network. No mocked modulo in these windows: original reciprocal multiply 0xAAAAAAAB, unsigned high product, shift and subtraction implement wrap modulo196608. UUF uses upper32 of unsigned product without signed-fraction left shift (ADI [SHARC programming reference](https://www.analog.com/media/en/dsp-documentation/processor-manuals/ADSP-2136x_2137x_214xx_pgr_rev2.4.pdf), fractional multiplier discussion). Interpreter handles observed arithmetic, DM moves, parallel old operands, conditional branches with delay slots and counted loops; synthetic stack and ABI registers; strict missing DM read checks. It is intentionally limited, not a general SHARC simulator; flags, float32 rounding versus original extended precision, and full calling environment are not exhaustively modeled.

### Two refinements to U2 comparisons

- Plate has 11 allocated taps per output, but A uses only10 (last coefficient zero) and B uses11. **22 independent unit-tap probes** of actual Plate instruction window confirm weights, other output zero in this isolated condition. A weights /127: 64,-64,48,-64,48,-64,48,64,-64,48,0. B: 64,-64,48,64,-64,48,-64,64,48,-64,48. Preserve actual CP asymmetry; do not normalize it or copy U2 output sum. This supersedes earlier generic 11-output statement.
- Spring previously unmatched44/127 is accounted for by folded input gain: 10*(44/127) = 3.4645669 (405DBB78 at12CBC1); unscaled input for this network is supplied in F4, stored at23470 with gain10, and the subsequent accumulator follows the folded law. Static 72/73 literal count remains historically correct, but missing literal is no longer evidence of a different coefficient.

### Reproduce and continue

Run from SHARC repo root (path to pinned STM32 LDR as appropriate):

```sh
node sharc-cces/tests/legacy/verify_reverb.mjs ../pangaea_cp100fx/src/application/Pangaea_CP100FX_1.ldr
```

The test function was actually executed in the JS analysis runtime on pinned LDR data; Node CLI wrapper is provided for local reproduction (not separately executed here). Git blob check rejects a different LDR. legacy_reverb_fixtures.h (historical reference; not retained in dev: `../../sharc-cces/tests/legacy/legacy_reverb_fixtures.h`) stores original-window fixture outputs and all final touched ring-cell values for six modes (seed1, scale1, cursor196000, phase.31, x.12, Time.55, Diffusion.4, damping.65/.35, width255 except Gate/Reverse zero, Spring Time wire19). Seeded ring value at index i is float32(sin(i*.071+1)*.4). Offsets in fixtures are relative to cursor. The JSON from verifier contains corresponding fixture cells. Use them for a subsequent independent C reference regression; the header is a fixture, not a C DSP kernel. Scripts and fixtures are research-only.

Next: port these six tested mathematical networks to isolated C with fixtures, full-ring state and long impulse tests; separately recover CP Default type0 (12AD27 onward), outer phase/cursor advance (12B4CC onward), pre-delay, enable/tails and exact parameter dispatch. No C port, target equivalence or production integration claimed for Stage7D.


## Stage7E — isolated C core for six verified modes

legacy_reverb_core.h (historical reference; not retained in dev: `../../sharc-cces/source/legacy_modules/legacy_reverb_core.h`) translates the previously verified mathematical networks into C99: types1..6, original 196608-float ring, exact initialized DM tables, segment layout, two modulated all-passes, mode-dependent injection and return coefficients, asymmetric Plate sums, fixed-offset Spring and seven Time coefficients. Core does not advance cursor or phase; caller supplies explicit controls, valid layout and cursor. Gate/Reverse ignore modulation width. Separate cursor helper wraps modulo196608; original outer wrapper, predelay, enable/tails, type changes, Default, production memory and deadline are not implemented. No U2 source files imported.

verify_reverb_sequence.mjs (historical reference; not retained in dev: `../../sharc-cces/tests/legacy/verify_reverb_sequence.mjs`) executes actual original core windows for 1024 sequential ticks for each of six modes (6144 ticks total), retaining ring state. Explicit harness advances cursor and phase (not original wrapper), cursor5 starts near wrap, phase1.99 with step.001 wraps at >2, size.3, decay.55, diffusion.4, damping.65/.35, Spring Time19; deterministic nonzero ring (i*17%251-125)/1024 and periodic input (i%37-18)/512. Produces two output sums, two squared-energy sums, final whole-ring sum/energy, and 16 sampled output pairs per mode. Actual JS tool execution on pinned LDR completed. An initial 32768-tick-per-mode attempt timed out; no result claimed for that run. Reproduce from repo root with Node18+:
```sh
node sharc-cces/tests/legacy/verify_reverb_sequence.mjs ../pangaea_cp100fx/src/application/Pangaea_CP100FX_1.ldr
```
Node wrapper not separately executed here. The C test compares aggregate metrics and the final output pair (not every sequential output or memory cell). Also recomputes 96-word layout fingerprints over 128 sizes for each of the five modes (word-wise FNV-style hashes from original setup interpreter: Hall9c821f66, Roomb7f51284, Platef0fcb059, Gatee3d07f7d, Reverse4cfc1a0d; hashes are regression checks, not independent word-by-word proof).

Actual GCC host test (historical reference; not retained in dev: `../../sharc-cces/tests/test_legacy_reverb_core.c`), normal C99 -O2 -Wall -Wextra -Werror -ffp-contract=off, separately -O1 -g with ASan+UBSan:
```text
PASS 11797275 checks, max fixture out 0 state 2.98023224e-08, sequence aggregate 9.00053419e-06
```
Both runs pass. Single-tick original fixtures compare both outputs and all196608 cells per mode (including untouched cells); exact fixture header blob33a178e1db42ad3511b640a3693241f15204cd74 verified locally. C header blobf1a86a7f0009b869235e3358eea95f0ef6c4f661, test167754c0ee113bbff7595221fd35868e52ef385d. Host test uses all five layout sweeps, six single-state fixtures, six sequential comparisons, and 18 impulse runs (six modes x scale .3/1/6 x393216 ticks each, two complete ring wraps; nominal16.384s per run, total7077888 core ticks). Explicit phase step.000031, fixed control values as above, impulse .12. All finite/bounded under those conditions, nonzero output energy, finite final ring; measured peak range0.023170717..0.075871147, energy0.15103105..0.42289897. These long tests are host-only sanity/stability observations, not original long IR parity or proof of stability for all parameter combinations. No CCES build/target. Next Default and outer wrapper.

Stage7F: [Default](reverb-default-reconstruction.md) recovers both feedback paths, 16 independent comb + 8 diffusion lines, writable256-sample short input delay, phase/cursor. Original window12 states and 2x1024 sequential ticks; isolated C PASS2290616 normal and ASan/UBSan. Explicit lengths/gains only; exact Default coefficient setup and outer wrapper still open. All seven C sample cores now exist, not full MCU-facing effect.


## Stage7G — verified PreDelay and common phase/cursor advance

Original SW12ACEA..12AD26 (end exclusive, type0 continuation used to delimit common preamble). R4/F4 is core input, I2 points to source. At12ACF6 `857E 1810 8011` performs 14-bit FEXT of cursor+delay and loads input. 12ACF9 parallel move to M3 and F1=F0+F0; 12ACFC writes **twice the input** to ring at the original cursor, then delayed-slot12AD04 reads masked offset. Thus write-before-read, including zero delay. Cursor decrements modulo16384 (78668A), read at (old_cursor+78668B)&16383, output F4=read*782667*782666 (size-related gain, input fade). C00CA stores input to core. Applies before type dispatch; no complete enable/tails state machine inferred. Wire PreDelay 129*v, valid0..127 maps to0..16383 ticks (0..682.625ms at nominal24k); setter observed earlier, not part of this executed window. Out-of-range offsets wrap under mask, not a public API requirement.

Types1..6 post-core SW12B4CD..12B4F5: phase83A412 += C012C, reset0 only if >2 (not >=2), cursor83A478 decrements modulo196608. R2 holds next cursor at window end; exact delayed store `1102 0083 A478` at12B4F7 confirmed, epilogue not executed. Default differs: phase advances before its short-delay reads and wraps above1, core updates own pointers. Shared PreDelay precedes both.

verify_reverb_io.mjs (historical reference; not retained in dev: `../../sharc-cces/tests/legacy/verify_reverb_io.mjs`) extends limited decoder for the observed shift+DM instruction and compares original windows against mathematical expectations. 48 PreDelay cases (4 cursors x6 delay offsets including wrap x2 gain sets), all786432 ring cell checks, exact output (maxOut0), 36 phase/cursor cases with exact comparison. Synthetic caller pointers/stack, no complete function ABI or target execution. Actual JS tool run on pinned LDR; CLI wrapper not independently run. Reproduce:
```sh
node sharc-cces/tests/legacy/verify_reverb_io.mjs ../pangaea_cp100fx/src/application/Pangaea_CP100FX_1.ldr
```

legacy_reverb_io.h (historical reference; not retained in dev: `../../sharc-cces/source/legacy_modules/legacy_reverb_io.h`) implements these independent pre/post helpers, not full effect wrapper. Host test (historical reference; not retained in dev: `../../sharc-cces/tests/test_legacy_reverb_io.c`) GCC C99 -O2 -Wall -Wextra -Werror -ffp-contract=off, separately -O1 -g ASan+UBSan both actually executed PASS983336 checks: same48 preamble fixtures and every ring cell, all128 delay argument values, 6 x32768 impulse ticks checking exact sample alignment, 36 phase/cursor combinations. Header blob5ab71954f0bb23a3f2b9c16764cad74aa76c8961, test76b625e94343ce0b79205d4b584742c75c048609. No production integration. Next Default coefficient init and full enable/disable, tails, mode-change and wet/ramp wrapper; then Delay wrapper and other effects.

Stage7H: [Delay/Reverb half-rate runtime and control completion](time-runtime.md). Default negative gain and exact line layout, Delay phase/hold and compensated D2, ordinary/override wet and Tails transitions, isolated combined C runtime. Reduced original-window checks and host PASS461249. Tail wire0=On; nonzero=Off. Original 48k return/send, final mix, full command adapter and target precision remain open.
