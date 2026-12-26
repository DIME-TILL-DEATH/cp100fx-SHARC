# Ultima U2 — source-assisted MONO DSP reconstruction (stage 4D)

> Historical MONO firmware research, not a current implementation guide. Old research source paths, scripts, build commands and test results below describe the original investigation only; those files are not retained in dev. Maintained code and runnable tests: [effect-library](../../sharc-cces/effect-library/README.md). Current decisions: [library-decisions.md](library-decisions.md). Numerical estimates are not target measurements.

2026-12-25. Owner supplied the hypothesis that original CP100FX and Ultima U2 effects may share algorithms; original developer unavailable. Comparison source pinned to [ultima_u2_src d5828215fdbca7ad89335309e34c4568112802b3](https://github.com/DIME-TILL-DEATH/ultima_u2_src/tree/d5828215fdbca7ad89335309e34c4568112802b3). MONO LDR blob 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6. Read-only inspection of U2, no changes to that repository or STM32. Source links are immutable. Shared lineage of specific data and algorithm families is strongly evidenced; author/history and complete implementation identity are not established. Treat U2 as a comparative oracle, never substitute it wholesale for MONO binary evidence.

## 1. Exact data comparisons — performed on actual repositories

Parsed original LDR tag3/4 records, no target execution. For amp C initializer arrays parse decimal tokens including sign/exponent and optional f suffix, round to IEEE float32, compare uint32 words to first 128 words of each of 22 DM banks; tested both forward and reverse source order. Every one of 14 arrays has a forward match 128/128, RMS zero. For integer timing arrays compare complete initialized arrays (C implicit zero fill included) across all initialized DM; also searched float32 and half-length/scaled variants, exact integer matches reported below. This is a real cross-repository data comparison, not a generic mathematical test.

### Power Amp

Source [amp_imp.cc](https://github.com/DIME-TILL-DEATH/ultima_u2_src/blob/d5828215fdbca7ad89335309e34c4568112802b3/ultima_u2/src/application/amp_imp.cc) blob 13435b114996bce8ebc35435fee96f912a978c45, [set_fir_amp](https://github.com/DIME-TILL-DEATH/ultima_u2_src/blob/d5828215fdbca7ad89335309e34c4568112802b3/ultima_u2/src/application/gui.cc#L288-L308), [init.h](https://github.com/DIME-TILL-DEATH/ultima_u2_src/blob/d5828215fdbca7ad89335309e34c4568112802b3/ultima_u2/src/application/init.h#L12-L19). Ultima 128 taps, CP 1024 taps.

| U2 array | CP source DM bank(s) | CP type | Exact float32 words |
|---|---|---|---:|
|PP_6L6|B20D0|0|128|
|PP_EL34|B24D0|1|128|
|SE_6L6|B28D0|2|128|
|SE_EL34|B2CD0|3|128|
|tc_1|B30D0|4|128|
|fender|B34D0|5|128|
|jcm800|B38D0|6|128|
|lc50|B3CD0|7|128|
|mes_vint|B40D0, B58D0|9,15|128|
|mes_mod|B44D0|10|128|
|Pr0_Re0_5150|B48D0|11|128|
|Pr5_Re5_5150|B4CD0|12|128|
|Pr8_Re7_5150|B50D0|13|128|
|Pr9_Re8_5150|B54D0, B74D0|14,22|128|

1792/1792 comparisons selecting one matching bank per source array. Two duplicate matches are consistent with previous full-bank equality. U2 set_fir_amp reverses source order to CMSIS coefficient storage and numbers Flat as 0; CP Flat is 8. CP GUI labels types9/10 Calif mod/vint while the underlying U2 arrays are named mes_vint/mod respectively. Preserve actual CP labels and numeric type IDs, do not rename presets. CP type14/22 now have an evidence-backed coefficient identity (Pr9_Re8_5150), not necessarily the same GUI label. Do not truncate CP FIR to 128 taps or assume CMSIS coefficient order is SHARC order.

### Early Reflections / Reverb

Source [early.cc](https://github.com/DIME-TILL-DEATH/ultima_u2_src/blob/d5828215fdbca7ad89335309e34c4568112802b3/ultima_u2/src/application/Reverb/early.cc), [early1.cc](https://github.com/DIME-TILL-DEATH/ultima_u2_src/blob/d5828215fdbca7ad89335309e34c4568112802b3/ultima_u2/src/application/Reverb/early1.cc), [hall.cc](https://github.com/DIME-TILL-DEATH/ultima_u2_src/blob/d5828215fdbca7ad89335309e34c4568112802b3/ultima_u2/src/application/Reverb/hall.cc), [room.cc](https://github.com/DIME-TILL-DEATH/ultima_u2_src/blob/d5828215fdbca7ad89335309e34c4568112802b3/ultima_u2/src/application/Reverb/room.cc), [plate.cc](https://github.com/DIME-TILL-DEATH/ultima_u2_src/blob/d5828215fdbca7ad89335309e34c4568112802b3/ultima_u2/src/application/Reverb/plate.cc), [reverse.cc](https://github.com/DIME-TILL-DEATH/ultima_u2_src/blob/d5828215fdbca7ad89335309e34c4568112802b3/ultima_u2/src/application/Reverb/reverse.cc). All 18 scanned declarations have complete integer matches (250/250 declared words selecting one address per array, includes implicit zero in reverse output arrays).

| Source array / length | CP DM exact match(es) | CP SW reference anchor |
|---|---|---|
|early_ind_def 30|B7E58|127995|
|hall plan 15|BD6F6, E48F8|1284E4,12A2C6|
|hall L 15|BD706|1284FB|
|hall R 15|BD716|12850C|
|hall shifts 8|BD726|128565|
|room plan 15|E4928, E4968|12B551,12BF9C|
|room L 19|E4978|12BF96|
|room R 19|E498C|12BF99|
|room shifts 8|E49A0|12BFDE|
|plate plan 15|BD6F6,E48F8|1284E4,12A2C6|
|plate L 11|E4908|12A2D9|
|plate R 11|E4914|12A2CB|
|plate shifts 8|E4920|no absolute full address reference in scan|
|reverse plan 15|E4928,E4968|12B551,12BF9C|
|reverse L 15|E4938,E4978|12B568,12BF96|
|reverse R 15|E4948,E498C|12B579,12BF99|
|reverse shifts 8|E4958|12B5D8|
|reverse shifts1 8|E4960|12B5DB|

Some matches overlap (hall and plate plans; room and reverse plans; reverse L/R are prefixes with padding that happens to match). Distinguish actual usage via references above. These distinctive integers and multiple address-specific setup routines are much stronger evidence than common filter constants.

Correction to stage4C: ER base table is exactly 30 initialized words at B7E58..B7E75 (tag4 count30), not nine. Loop `1279B6: 0C00 2500 0009` decodes LCNTR=0x25=37, REL24=9; seven following source words are initially zero in tag1 range B7E76... The 37-entry loop likely includes padding/additional state; only 30 active taps established by U2 and CP audio accesses BE86..BEA3. Exact runtime content of padding not assumed. [SLEIGH DO decoding](https://github.com/roblg/ghidra-sharc/blob/main/data/languages/sharc214xx.sinc). ER scale from12799B constant39863FDC*integer square + 0.3 -> BEAC; at127 this is 4.43 (approximately 0.3+4.13*n^2), not U2 linear 0.3+8.3553*n (gui.cc 356). U2 processes at48k; CP foreground nominal24k. U2 early buffer size31488 and CP ER uses mask/position0x3fff/0x4000 (1278E2..EF). Similar physical durations, not identical scaling or memory geometry.

ER processing SW127628..12790C uses all 30 scaled indices BE86..BEA3 and distinctive float weights: 3F3366CE (=89/127 ~0.7007874) at127695, 3E091224 (=17/127) at12770B, 3DE1C387 (=14/127) at127708, 3F458B16 (=98/127) at1277C5, 3E9D3A75 (=39/127) at1277C8, 3F010204 (=64/127) at1277F9. These match U2 all-pass/diffusion and left/right summation weights. U2 has two variants early_refl/early1 with different tail addresses and input gain; don't choose one without CP trace. Need reconstruct actual indexed read/write order and absolute addresses.

Reverb candidate init dispatch12B42B: table80A405 contains six branch slots (selector transformed by decrement, see12B44D..463), calls setup1284B8 (hall),12BF50 (room),12A290 (plate), spring path,12B523 (Gate/Reverse). Runtime dispatch12B4B3 uses table80A40B; type1..6 candidate mapping:
| Type | Runtime target SW | Evidence |
|---:|---|---|
|0 Default|separate route, unresolved|U2 early1 but CP type0 branch needs trace|
|1 Hall|1286BC|hall setup/tables and12B4C6 call|
|2 Room|12C133|room setup/tables and12B4FB call|
|3 Plate|12A462|plate setup/tables and12B505 call|
|4 Spring|12CB10|12B50F call; U2 spring source available|
|5 Gate|12B731|shared dispatch12B519|
|6 Reverse|12B731|shared dispatch12B519|

Confirm actual selector arithmetic/indirect branch and type0 route before claiming complete CFG. U2 [DSP_inst.h](https://github.com/DIME-TILL-DEATH/ultima_u2_src/blob/d5828215fdbca7ad89335309e34c4568112802b3/ultima_u2/src/application/Reverb/DSP_inst.h) expresses a rotating delay-memory accumulator machine: replace/accumulate weighted read, write before gain, two saved accumulators. It supplies a useful candidate semantics for transcribing SHARC operations and network graph. Exact tap/control/phase arithmetic and accumulation precision still require binary evidence. [spring.cc](https://github.com/DIME-TILL-DEATH/ultima_u2_src/blob/d5828215fdbca7ad89335309e34c4568112802b3/ultima_u2/src/application/Reverb/spring.cc) supplies spring candidate, not yet compared fully.

## 2. First-order LPF/HPF recovered

Source [FirststFilt.h](https://github.com/DIME-TILL-DEATH/ultima_u2_src/blob/d5828215fdbca7ad89335309e34c4568112802b3/ultima_u2/src/application/FirststFilt.h) blob ff40cf1d26d85a40c89149f7d6f336a33593219e. CP helper SW128ED7..128F2A (HPF, LPF pair); 128F2B and128F55 equivalent pair for EQ; 127CC4 Chorus HPF, 1281FB Flanger HPF, 12A155 Phaser HPF. Other instances in Delay/Reverb. Literal 40C90FDB = float 2*pi, 47BB8000 = 96000. HPF at128ED7: delayed arithmetic sum, reciprocal/divide helper, multiply by96000; stores C0044 (positive feedforward), C0046 (feedback), C0045 (negative feedforward); LPF128F01 stores same feedforward C0040/C0041 and feedback C0042. This closely matches exact U2 coefficient law rather than tangent-prewarped biquad.

Use feedforward b0,b1 and signed feedback a1 convention:
```
w = 2*pi*f
D = 96000+w
a1 = (96000-w)/D
LPF: b0=b1=w/D
HPF: b0=96000/D; b1=-b0
y[n] = b0*x[n] + b1*x[n-1] + a1*y[n-1]
```
Recurrence is source-assisted; per-instance CP consumers and state ordering remain to audit. Important: retain literal 96000 rather than silently changing to48000 in half-rate effects. At 24k update rate effective digital cutoff for same argument is half the 48k case; also this transform uses w directly, not tan prewarp. Number of cascaded sections, on/off bypass and filter placement vary by effect and are not inherited from U2.

## 3. Gate and Compressor

Source [Gate.h](https://github.com/DIME-TILL-DEATH/ultima_u2_src/blob/d5828215fdbca7ad89335309e34c4568112802b3/ultima_u2/src/application/Gate.h), [compressor.h](https://github.com/DIME-TILL-DEATH/ultima_u2_src/blob/d5828215fdbca7ad89335309e34c4568112802b3/ultima_u2/src/application/compressor.h), [AttRelEnv.h](https://github.com/DIME-TILL-DEATH/ultima_u2_src/blob/d5828215fdbca7ad89335309e34c4568112802b3/ultima_u2/src/application/AttRelEnv.h), [init.h](https://github.com/DIME-TILL-DEATH/ultima_u2_src/blob/d5828215fdbca7ad89335309e34c4568112802b3/ultima_u2/src/application/init.h#L24-L33). Gate threshold and attack/decay laws previously recovered match U2. CP helper126DDD uses threshold conversion constant3DEBC8E3 (ln10/20) and exp candidate124F93; attack/decay paths divide1000 by48000*milliseconds. Defaults table B7E1A..1C {-50,1,100}; state initialization126E35 sets B7E4A/B7E4C zero, fs48000, state1. CP processing126E83..126F3E:
- abs input at126E83, compare envelope B7E4A and reset to zero on non-increase;
- mode B7E51, gain B7E4C, threshold B7E4B, attack increment B7E4D, decay increment B7E4F;
- states1 Closed,2 Opening,3 Open,4 Closing, corresponding stores at126EBB,126EEB,126F29,126F36; clamp to0/1 and reopen on threshold during closing.
Unusual detector reset is present in U2 too; preserve it in reference, do not replace with a textbook peak hold. Actual one-sample boundary timing still source-assisted pending emulation. Gate input sidechain location in CP not inferred from U2 (U2 processes right input for gate).

Compressor important correction: CP MCU position4 is named KNEE but U2 corresponding parameter is Release and CP helper uses the same release coefficient law. ID29 nested second table B7E15..19:
| Pos | SW helper | Recovered control | DM |
|---:|---|---|---|
|0 Threshold|126C95|candidate -24-36*sqrt(n), CP integer conversion before helper vs U2 float|B7E42/24|
|1 Ratio|126CE2|Rmakeup=7+120*n; slope=(127-v)/127|B7E28, B7E0D; raw B7E40|
|2 Volume|126D00|integer-converted 20*n dB argument|B7E41|
|3 Attack|126D0D|exp(-1000/(48000*(0.5+17*n)))|B7E48|
|4 Knee (MCU)|126D31|exp(-1000/(48000*(100+1000*n)))|B7E49|

At126CE2..CFF, ratio constants 3F71E3C8 (120/127), 3C010204 (1/127), 40E00000 (7) and stores after dual compute. Attack literals3E091224 (17/127), 3F000000 (0.5), 473B8000 (48000), C47A0000 (-1000). Release path126D31 reuses predispatch F1=40FBF7F0 (1000/127), F0=42C80000 (100) from126C8D..93. Both paths call exp candidate124F93. Audio126D79 reads B7E48/B7E49 together, compares current/previous envelope then uses a selected coefficient; log-to-dB literal410AF967 (8.685889244) at126D92 and dB-to-log3DEBC8E3 at126DBE. Supports attack/release envelope, not static soft-knee shape. Actual CP gain staging/offset/rounding still to transcribe. U2 envelope DC_OFFSET=1e-25; exact literal not found in scanned CP SW range, do not assume same offset. U2 actual dB slope is (1-n)-1 for reduction, not standard compressor ratio parameter. U2 makeup uses threshold and Rmakeup, output scale 0.01; CP126C95..D7A uses related values but literal0.007 (3BE56042), not 0.01. No copied full compressor.

## 4. EQ and Preamp — strong source match with differences

[filt.h](https://github.com/DIME-TILL-DEATH/ultima_u2_src/blob/d5828215fdbca7ad89335309e34c4568112802b3/ultima_u2/src/application/filt.h) blob f24a85896eacb8a7aaf24cb0b232b7f036e787de; [filt.cc](https://github.com/DIME-TILL-DEATH/ultima_u2_src/blob/d5828215fdbca7ad89335309e34c4568112802b3/ultima_u2/src/application/filt.cc). Five base frequencies and integer signed offsets match CP exactly. U2 Q parameter law is different (cubic reciprocal-like factor), CP retains previously proven piecewise law from STM32 and LDR. U2 peaking and shelf coefficient code strongly guides CP1293DA (five-band EQ),12906A (peaking helper),128F7F (high shelf),129671 (master low shelf). CP literals 10 and 0.025, pi/Fs, two sin/cos helper calls and divisions match peaking/shelf families. Candidate peaking form: A=10^(g/40), w=2*pi*f/48000, alpha=sin(w)/(2Q), norm=1+alpha/A; b={1+alpha*A,-2*cos(w),1-alpha*A}/norm; signed feedback={2*cos(w),alpha/A-1}/norm. Need audit exact recurrence and extra scaling. Do not copy U2 Q mapping or Presence 5000Hz; CP Presence literal6000Hz.

Tone-stack pre_param is exceptionally close. Let v be unsigned CP wire byte and equivalent U2 shifted signed control (source adds64), k=v-63. The following candidate arguments (g dB, f Hz, Q/slope) are supported by the branch structure and unusual bit-identical float literals, not yet all operands/delay slots traced:
| Control | v<=63 | v>=64 | CP state / helper |
|---|---|---|---|
|Low|g=19*v/63-12, f78, Q0.39|g=7+2*k/64, f78, Q0.39|C00A6,12994D..99B3|
|Mid1|g=0, f460, Q0.49|g=6*k/64, f460, Q0.49|C00BA,1299B4..A3F|
|Mid2|g=6*v/63-6, f604, Q1.1|g=3*k/64, f800, Q0.44|C00BF|
|High shelf|g=16.11*v/63, f6000, slope0.3|g=16.11+9.764*k/64, same f/slope|C00B5,129A40..B21|
|High peak1|g=-4*v/63, f602, Q0.71|g=-4-k/64, f=366+236*(127-v)/63, Q0.71|C00AB|
|High peak2|g=8*v/63-2, f1920, Q0.3|g=6+2*k/64, same f/Q|C00B0|

Examples of exact constants: 19/63 3E9A69A7 SW129958; 2/64 3D000000 at12998B/129AF8; 3/64 3D400000 at129A1C; 16.11/63 3E82ECFC at129A4F; 9.764/64 3E1C3958 at129AB5; -4/63 BD820821 at129A64; 236/63 406FBEFC at129ADA; 8/63 3E020821 at129A7D. This evidence is more specific than generic RBJ coefficients. Preserve CP Gain/Volume laws (different U2 drive/volume curves), exact state ordering, and six sections total. No C port of these candidate branches until full operands checked.

## 5. Power Amp and output nonlinearities

[init.h](https://github.com/DIME-TILL-DEATH/ultima_u2_src/blob/d5828215fdbca7ad89335309e34c4568112802b3/ultima_u2/src/application/init.h#L320-L352) contains unusual soft_clip_amp and out_clip curves. Direct CP float fingerprints and state data:
- amp uses Master B7B08 at1261D8/126592, abs and compare0.1618 (3E25AEE6), linear scale4.294115 (40896964), high branch constants0.11 (3DE147AE),0.033 (3D072B02),0.81 (3F4F5C29),0.2 (3E4CCCCD), at126724..737 /126812..827. Strong candidate magnitude y=4.294115*x for x<0.1618, else 0.2+0.81*(x-0.11)/(abs(x-0.11)+0.033), restore sign. CP B7B09/B7B0B applied near1261F8..203; coefficient bank/Flat flags around same path. Exact channel routing and saturation order need CFG.
- output limiter after Tremolo: 0.91838997 (3F6B1B9B at126674), 0.9486 (3F72D773 at12669D), 0.001 (3A83126F at1266AE/6D5), 0.98 (3F7AE148 at1266B3/6DA). Candidate same out_clip curve using magnitude and sign. Confirm exact input/output register and conversion. This corroborates earlier Tremolo late position, not U2 chain itself.
- Preamp two-stage asymmetric clip from [distor.h](https://github.com/DIME-TILL-DEATH/ultima_u2_src/blob/d5828215fdbca7ad89335309e34c4568112802b3/ultima_u2/src/application/distor.h) remains candidate: distinctive0.6964 and1.29995 literals not found as full immediate in CP scan. Do not assume same clip. Power Amp Master/Level curves are different in U2 (1+20*n² and0.01+0.99*n⁴); CP curves remain as stage4C. U2 uses FIR128 and additional gain0.6; CP cannot inherit it blindly.

## 6. Other effect comparisons and explicit differences

| Family | Common evidence | Difference / constraint |
|---|---|---|
|Flanger|[flanger.h](https://github.com/DIME-TILL-DEATH/ultima_u2_src/blob/d5828215fdbca7ad89335309e34c4568112802b3/ultima_u2/src/application/flanger.h): piecewise mix, width1023*n², delay1024*n, feedback0.9*n, HPF same|U2 uses 2048-sample ring and triangle/sine/3-voice fractional reads; rate stored0.0001*n² and phase increment twice (type2 1.3x), CP setter0.0002*n²; verify phase update and mode-specific scale in128234. U2 bypass ramp calculated but multiplication commented out, do not inherit.|
|Phaser|[phaser.h](https://github.com/DIME-TILL-DEATH/ultima_u2_src/blob/d5828215fdbca7ad89335309e34c4568112802b3/ultima_u2/src/application/phaser.h): exact Rate, Center, Width, sqrt feedback, HPF; triangular modulation, squared range, cascaded all-pass with feedback|U2 dry always unity, wet=v/127; CP mix piecewise and more stage options (CP GUI4..12, U2 4/6/8). Need exact CP cascade count and bounds.|
|Delay|[delay.cc](https://github.com/DIME-TILL-DEATH/ultima_u2_src/blob/d5828215fdbca7ad89335309e34c4568112802b3/ultima_u2/src/application/delay.cc): LPF/HPF, feedback, modulation range510 and phase step, two taps/linear interpolation, forward/reverse crossfade candidate|U2 48k, int16 ring, time*48, wet=n², D2 gain n², pan with 126-v. CP 24k float32 ring, time*24, recovered wet law and D2/pan differ. Preserve CP reverse, smoothing and feedback order until traced.|
|ER/Reverb|18 exact timing arrays, all-pass weights, multiple internal variants and accumulator primitives|U2 effects mutually exclusive/shared memory in [audio_process.cc](https://github.com/DIME-TILL-DEATH/ultima_u2_src/blob/d5828215fdbca7ad89335309e34c4568112802b3/ultima_u2/src/application/audio_process.cc); CP foreground independent calls. Different sample rate, sizes, mix/time/detune/predelay laws. Extra CP RV11/12 still unknown: 12AF2A/12B00E consume flags around tail/fade, not proven U2 predelay feedback controls rev_fed/rev_nofed.|
|Chorus/Tremolo/RF|No standalone matching modules identified in U2 application inventory|Reverb chor() is interpolating modulated read, not proof CP Chorus. Continue CP-only reconstruction; do not assume U2 lacks all variants elsewhere.|
|Routing|U2 source has pre/post EQ/PH/FL, Gate, FIR and stereo effects|U2 ordering differs (second PH/FL before cabinet, exclusive time effects, no standalone Tremolo). Never use U2 order to override CP ISR/GUI evidence.|

## 7. Isolated reference and host test

legacy_filter_dynamics.h (historical reference; not retained in dev: `../../sharc-cces/source/legacy_modules/legacy_filter_dynamics.h`) implements first-order coefficient math/recurrence, compressor Ratio/Attack/Release controls, Gate coefficient math and source-assisted state machine. Independently authored C from recovered equations; no direct U2 source file imported. Does not include full compressor, peaking/shelf or Preamp algorithms. Valid domains: unsigned 0..127 controls, positive filter cutoff, positive attack/decay ms, valid gate states. Float host math not original SHARC libm. Actual local test:
```sh
cc -std=c99 -O2 -Wall -Wextra -Werror -ffp-contract=off -Isharc-cces/source/legacy_modules sharc-cces/tests/test_legacy_filter_dynamics.c -lm -o /tmp/test_legacy_filter_dynamics
/tmp/test_legacy_filter_dynamics
# PASS: 18070 host checks
```
Includes all128 parameter settings, both LPF/HPF coefficient checks and 64 impulse samples against double reference, compressor four control values, gate coefficients and explicit state transitions/retrigger. Header blob6690f0a51a06e61833317913a3d1043fbedfdfc2; test blob398ec9c894741f1d7f01f0121935d4e4bb5de651. This verifies our host implementation, not numerical equivalence to original LDR or exact U2 execution.

## 8. Next reconstruction priorities

Use the verified source as a guide for CP assembly, with per-block evidence and differences documented. First finish peaking/shelf helper operands and six-section Preamp tone stack; then nonlinear amp/output clip, gate/comp consumer and FL/PH states. Map ER 30-tap arithmetic and Reverb runtime handlers against U2 accumulator primitives and matched tables; preserve CP timing and memory. Then Delay ring/feedback and remaining Chorus/Tremolo/RF from binary. Stage4 is substantially advanced but full module/source equivalence remains open. No target test, original-LDR execution, CCES build, production/NAM or STM32 changes.

## Stage 4E refinement

[BiQuad/dynamics reconstruction](biquad-dynamics-reconstruction.md): peaking coefficient storage order B2,B1,B0,-A2,-A1; master low shelf120Hz slope0.71; six tone arguments verified against CP setter branches. Compressor epsilon found in initialized DM B7E0B/0C (15F79688); envelope/gain consumer and makeup0.007 decoded. Static Amp/limiter reference. Host PASS25640 checks, not original execution. This supersedes earlier uncertainty about epsilon and compressor sample recurrence.

## Stage7A sample-level refinement

[Modulation and ER](modulation-er-reconstruction.md): CP FL one tap, two waveform families; PH actual loop count raw+3 and one fixed stage, ramp applied. CP ER network matches early1 addresses and weights but not input*4; actual 236-instruction restricted interpretation vs network confirms outputs and memory on 10 synthetic states. No U2 wholesale port or bit-exact claim.

## Stage7B refinement

[Reverb](reverb-reconstruction.md): 72/73 distinct per-mode sign-masked literal magnitudes match CP (Hall 11/11, Room15/15, Plate9/9, Gate/Reverse20/20, Spring17/18). CP Default is a distinct network, not U2 early1; shared tables do not imply shared full execution. [Delay core](delay-core-reconstruction.md): CP reverse has three multiplicative fades, foreground HPF and LPF operate independently on selected first tap and write same feedback variable. Preserve CP float ring, 24k and routing differences. Full executable kernels still open.

Stage7C: Owner requested correcting CP Delay HPF/LPF overwrite. [Delay sample core](delay-core-reconstruction.md) implements serial feedback HPF→LPF, preserves old overwrite only for diagnostic parity. Same 24k and ring/other controls, no U2 wholesale port. Restricted original comparison and separate corrected host impulse test.

## Stage7D refinement

[Reverb](reverb-reconstruction.md): mathematical kernels for Hall/Room/Plate/Spring/Gate/Reverse compared to actual restricted original instruction windows. Plate A10/B11 active taps confirmed with22 isolated probes; Spring missing44/127 literal folded with input gain10. Six mode networks verified on66 states, including all ring cells; layout tables and Spring Time sweep pass. JS model and original-window C fixtures, no compiled C port or production integration. Default separate.
