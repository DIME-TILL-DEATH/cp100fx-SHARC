# Stage 7A — Flanger, Phaser, Early Reflections sample cores

> Historical MONO firmware research, not a current implementation guide. Old research source paths, scripts, build commands and test results below describe the original investigation only; those files are not retained in dev. Maintained code and runnable tests: [effect-library](../../sharc-cces/effect-library/README.md). Current decisions: [library-decisions.md](library-decisions.md). Numerical estimates are not target measurements.

2026-12-26. Original MONO LDR Git blob 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6. Comparison source U2 pinned d5828215fdbca7ad89335309e34c4568112802b3. SW/DM addresses as in earlier analysis. See [remaining controls](remaining-controls.md), [Ultima comparison](ultima-cross-reference.md) and [FIR/IR](fir-ir-reconstruction.md). FL/PH: local instruction/operand tracing and source-assisted reference, not complete target execution. ER: stronger comparison against actual instruction parcels using a deliberately limited interpreter.

## 1. Flanger ID13, SW128234..1283BC

[U2 flanger.h](https://github.com/DIME-TILL-DEATH/ultima_u2_src/blob/d5828215fdbca7ad89335309e34c4568112802b3/ultima_u2/src/application/flanger.h) shares topology but NOT the type2 three-voice branch or rate arithmetic. [CP GUI](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/gui/menus/modulesmenu/guimodules.cc) exposes only Triangle/Sinus. CP actual core has one interpolated read pair.

| DM | Role | SW |
|---|---|---|
| BCEDC, BCEDD | phase, step |128267..128291|
| BCEDE | feedback coefficient |1282CD|
| BCEE8..BD6E7 | 2048-float ring |1282C7, 128316/319 FEXT length11 |
| BD6E8 | triangle intermediate |1282E1|
| BD6E9 | previous wet/feedback |1282CA,128330|
| BD6EA | cursor |1282C4,128344|
| BD6EB | wet enable ramp |128347,12837C|
| BD6EC/ED/EE | width, delay offset, type |1282C1,1282ED,128300|
| BD6EF/F0 | dry, wet |12836F..12837A|
| BD6F2..F5 | duplicated HPF history |128252..12828E|
| C0070 | waveform value |1282EA/2F2,128225|
| C0072..74 | HPF coefficients |128256..128264|

HPF processed once per invocation, current raw x retained for dry. Phase increment once (12826F), reset to zero if phase >1 (12827C COMP(1,phase), conditional LT move128280). Rate is CP0.0002*n^2, not U2 doubled0.0001 law. At1282D0/2D1 sum filtered sample and previous feedback*coefficient; store ring[cursor] before reading. Type0 folded triangle 2*phase or 2-2*phase (1282DC..1282F2), nonzero type uses one table read via12839F..1283BC ->128225. Sine index trunc(65535*phase), table DM66002A. Startup125CE9..125D10 fills 65536 entries with trig helper124EC3, angular step38C910A4, multiply0.5 after offset; exact table float values/helper not yet reproduced. Other tables67002A/68002A/69002A populated in same startup; do not substitute U2 int16 table or 3-phase LFO. Reference accepts caller-provided 65536 normalized float table.

1282F8 multiply width, unsigned conversion and fractional residual128306..12831C; add base delay and cursor, FEXT0:11 masks both read indices (128316/319). 128324..12832A returns (1-frac)*ring[i]+frac*ring[i+1], saved BD6E9. Cursor wraps 0->2048 then decrements (12832C..128344). Enable B7907 tests after core; enabled branch12836F..128388 mixes original dry*BD6EF and wet*BD6F0*old BD6EB; if old ramp <1, add0.01, no postincrement clamp evidenced. Disabled branch returns dry original, decreases ramp0.01 and clamps below0. ISR can gate calls completely; wrapper behavior when called disabled is not proof of actual tail execution. Preserve possible one-step overshoot rather than silently clamp both directions.

## 2. Phaser ID6, SW129FDB..12A154

[U2 phaser.h](https://github.com/DIME-TILL-DEATH/ultima_u2_src/blob/d5828215fdbca7ad89335309e34c4568112802b3/ultima_u2/src/application/phaser.h). CP uses same all-pass recurrence and HPF but its own piecewise dry/wet mix and ramp. E48D0 phase, D1 feedback, D2 width, D3 center, D4 step, D5 loop count. E48DF prior output feedback, E48E0 triangular modulation, E48E1 coefficient, E48E2 enable ramp. Fixed all-pass history E48F0, loop histories E48E4.., E48EF accumulator/output; HPF C00C4..C6 with histories E48F4..F7. 12A069..12A0A3: t=2*min(phase,1-phase)*width, a=clamp(center-(0.99*t)^2,0,0.99). 12A0A4..12A0B3 computes input after HPF + previous output*feedback. First section 12A0B6..12A0C2:
```
y = state - a*x;
state = x + a*y;
```
12A0C5 loads E48D5, 12A0D8 `0D02 0000 0013` LCNTR=R2, DO12A0EB; loop12A0DB..12A0EB one additional section per iteration, read E48E4 onward, store updated history. Final output E48DF at12A0EE. Enabled mix12A123..12A13D with old ramp, disabled ramp12A0F1..12A10D. Same phase reset and0.01 ramp behavior as FL. Source-assisted reference uses semantic state array, not literal legacy DM layout.

**GUI stage-count discrepancy:** 12A17F setter extracts raw wire value into R1, common dispatch loads R2=3 at12A197, case12A266 `4DFE 0E00 1212` computes R2=R1+R2 and stores E48D5 at12A269; only direct store in runtime case found. Initial E48D5=3. Thus wire 0..4 gives 3..7 loop sections + one fixed section =4..8 actual all-pass sections. STM32 [GUI](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/gui/menus/modulesmenu/guimodules.cc) setScaling(2,4), bounds0..4; [BaseParam](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/gui/menus/paramlistmenu/baseparam.cc) calls descriptor setter with raw data, [phaser setter](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/accessors/phaser_setters.cc) uses default_param_setter, [default setter](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/console/console_helpers.cc) stores/sends raw byte. Display 4/6/8/10/12 is not the observed loop count. Preserve actual wire law rather than silently use U2 array{3,5,7} or GUI scaling. Preset boot and target response still to compare.

## 3. Early Reflections ID17: actual core

SW127628..12790C, wrapper12790D. Ring B7E7E..BBE7D =16384 float words (64KiB), cursor BBE7E, input BBE7F, outputs BBE81/82, wet BBE84, ramp BBE85. Scaled indices BBE86..BBEA3, source B7E58..B7E75 exact 30 taps (see cross-reference). Size scale BBEAC=0.3+0.0002560605062*v^2 (constant39863FDC), active 30 offsets trunc(base*scale). Setter loop37 includes 7 non-active/padding slots; reference keeps active30. Cursor decrements modulo16384; FEXT 0:14 repeatedly used. Foreground wrapper consumes one input pointer and outputs two wet values, nominal24k rate. The actual network matches [U2 early1.cc](https://github.com/DIME-TILL-DEATH/ultima_u2_src/blob/d5828215fdbca7ad89335309e34c4568112802b3/ultima_u2/src/application/Reverb/early1.cc) rather than the separate early.cc output addresses, **without** early1 input*4. Source-assisted network then directly compared to the instruction sequence, not merely literal fingerprints.

Three diffusion sections (R=read from rotating ring, W=write before subsequent multiply):
| Stage | Read offset | Write offset | g |
|---|---:|---:|---|
|1|16240|16137|89/127|
|2|16320|16241|89/127|
|3|16370|16321|89/127|
For each: a=a-g*R(read), W(write,a), a=g*a+R(read). Write final a at offset2. Direct interpreter memory events at12767A/68F/69B,1276A0/6AF/6B4,1276B6/6C7/6CA,1276EE.

| Channel | 15 base taps | weights, numerator /127 |
|---|---|---|
|A|98,767,1226,1307,1530,1927,2210,2379,2724,2807,2930,3143,3248,3508,3638|17,14,7,11,11,6,5,8,4,4,7,4,4,3,3|
|B|543,862,1029,1593,1731,1852,2215,2229,2461,2676,2893,3010,3149,3431,3523|15,13,12,6,10,6,8,5,5,4,4,4,4,6,3|

For each channel, a=sum(weight*R(scaled tap)). Then W(16377,a), a=a*39/127+R(16372 for A,16375 for B)*98/127; W(16371 for A,16374 for B,a); a=2*a; W(16377,a); output=a+a*64/127. Shared cell16377 overwritten by B. Observed write addresses1277B4/7E1/7EB and1278B5/8D3/8D6. Parallel additions reorder terms; reference algebra is not bit-exact. No additional x4 input or U2 external memory geometry. Wrapper127927..127941 applies BBE84 wet and old BBE85 ramp to both outputs; ramp increments0.001 while enabled and below1, decreases0.01 otherwise, clamps below0. Foreground gating by ER enable remains separate: don't claim bypass tail behavior without tracing caller12AA5E.

## 4. Tests and original instruction comparison

verify_er.mjs (historical reference; not retained in dev: `../../sharc-cces/tests/legacy/verify_er.mjs`) implements only observed straight-line VISA subset, explicit raw32 register words and float32 rounded arithmetic, simultaneous compute/memory semantics (old operands), initialized synthetic ring/indices, assumed ABI M5=0,M6=1,M7=-1. Synthetic caller stack initialized at I6=0x1000000 with saved register at I6-1; strict read rejects any missing DM. Loads actual LDR tag3/tag4; checks original blob in Node CLI; no full SHARC ISA, flags, ABI, interrupts or 40-bit extended precision. Interprets 236 instructions SW12764F up to final branch1278D9, models two delayed stores at1278DC/DF; does not execute cursor branch, wrapper, startup or hardware. Independent mathematical network uses double intermediate sums with float32 ring writes. Actual JS tool execution on pinned LDR:
```json
{"fixture":{"N":236,"actual":[-0.44038647413253784,-0.09450866281986237],"maxOut":1.9650399418758013e-8,"maxMem":1.4901161193847656e-8},"states":10,"instructionsPerState":236,"maxOut":5.6324376052074854e-8,"maxMem":5.960464477539063e-8}
```
Every 16384-word ring compared in each tested state, including untouched cells. Ten synthetic seeds/scale pairs plus separate seed1 scale1 fixture. No claims of all input sequences, actual target register precision, or cycle count. Reproduce from SHARC repo root (Node18+):
```sh
node sharc-cces/tests/legacy/verify_er.mjs ../pangaea_cp100fx/src/application/Pangaea_CP100FX_1.ldr
```
The verifier function above was executed in JS analysis runtime on actual LDR bytes; Node CLI wrapper is for local reproduction, not independently executed on a local clone here.

legacy_modulation_er.h (historical reference; not retained in dev: `../../sharc-cces/source/legacy_modules/legacy_modulation_er.h`) independently authored FL/PH sample cores and ER network/wrapper; FL/PH math source-assisted, ER core binary-window compared. No original U2 source file imported. Host C99 test test_legacy_modulation_er.c (historical reference; not retained in dev: `../../sharc-cces/tests/test_legacy_modulation_er.c`) executed with GCC -O2 -Wall -Wextra -Werror -ffp-contract=off, using identical first-order API/recurrence copied into temporary test layout. PASS3935 checks; all128 size settings, tap bounds, real restricted-VISA ER fixture (two outputs and seven changed cells), ring wrap and ramp, FL interpolation/feedback, PH zero-coefficient impulse stage count, phase/clamp behavior. Compiled header blob 6abdc9a91e91ce5f477e2f0208e78e5f686ab8e2, test7a6fb1e55a8999b19725e7e4cd49b8223ef35771. No production includes or CCES project changes. Remaining FL/PH full original instruction comparisons and exact sine generation, invalid inputs, gate/reset semantics, full ER time-series and target verification. Continue RV modes and Delay.


Stage7J: [ER port / shared time-effect routing](er-port-reconstruction.md). Connected ID17 Mix/Size, FIR-only stereo return, actual disabled-foreground gating, dry/mix and B78D8 ramp. Corrected ER and Reverb send: each input adds both Delay return slots, final sum remains channel-local. Original restricted windows 56 cases max abs error 0. Updated compute model, host test source extended (new host build not run here). No production/NAM/STM32 changes.

Stage7K: [Flanger/Phaser sample and wire ports](modulation-port-reconstruction.md), 6 HPF/phase states +8 FL +8 PH original restricted window states, max abs error 0; FL full ring 16384 cells. ID13/ID6 positions0..7 isolated adapters, pre/post and enable explicit. C test source added, not compiled here. Compute ranges maintained. LED/ISR gating/preset init and target tests open. Next Chorus.
