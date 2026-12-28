# Legacy MONO — remaining module parameter reconstruction (stage 4C)

> Historical MONO firmware research, not a current implementation guide. Old research source paths, scripts, build commands and test results below describe the original investigation only; those files are not retained in dev. Maintained code and runnable tests: [effect-library](../../sharc-cces/effect-library/README.md). Current decisions: [library-decisions.md](library-decisions.md). Numerical estimates are not target measurements.

2026-12-25. Original LDR Git blob 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6. Scope: all remaining audio module families after [Tremolo](tremolo-reconstruction.md) and [Delay](delay-reconstruction.md). Read the current STM32 accessors and GUI and inspect the bounded parameter case regions in the initialized SW image. Not a complete decompiler/CFG or executable DSP module. SW = short-word program address; DM = normal-word data address. Sources: [STM32 accessors](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/tree/dev/src/application/accessors), [module_parameter.h](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/module_parameter.h), [GUI module menus](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/gui/menus/modulesmenu/guimodules.cc), [EQ display](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/gui/bitmaps/eq_bitmap.cc), [SLEIGH](https://github.com/roblg/ghidra-sharc/blob/main/data/languages/sharc214xx.sinc). [Nested case map](parameter-case-map.md) retains complete addresses.

Notation: v unsigned wire value 0..127 unless explicitly signed/enum; n=v/127, S=n*n. All laws below are algebraic, not bit-exact (legacy pow, sqrt, div and float rounding are not emulated). A = strong local instruction/constant evidence (sometimes cross-checked against MCU), B = partial/algebra inferred, helper or state semantics open, U = unresolved. Coefficient arguments are not automatically physical Hz, dB, seconds, or gain. No assumed clamping for invalid inputs. Use exact wire positions, not GUI ordering. Table entries can depend on predispatch and delayed slots.

## 1. Common modulation mix law

FL case1283E0, PH12A1A4, RF129DF1 and CH128157 use compare63, 3C820821 (1/63), 3C800000 (1/64), 42FE0000 (127), unity stores. Low branch: one unity, other v/63; high branch: swap and (127-v)/64. Candidate dry/wet mapping is consistent with increasing effect mix; physical consumer cross-check still required. Equivalent dry = min(1,(127-v)/64); wet=min(1,v/63). Contrast Delay/ER squared wet and Reverb 0.1-scaled wet. Do not substitute constant-power crossfade.

## 2. Chorus (ID5)

| Pos | MCU name | SW case / helper | DM state | Conversion / status |
|---:|---|---|---|---|
|0|Mix|128157|BBEB1, BCECA/BCECB|Common piecewise law; raw-normalized store BBEB1 in low branch (A); high branch128174 skips this store.|
|1|Rate|128189 ->1280D7|BCED8 raw, BBEAF|0.0002*S base (3951B717), type-dependent divide by3 for type>2 candidate (B); recalculates width/delay.|
|2|Width|128199 ->128096|BCED9 raw, BCEC6|1023*S base (447FC000), conditional factor1.5 based on type at1280C3..CF (B).|
|3|Delay|1281A9 ->127C5D|BCEDA raw, BCEC7|unsigned conversion of v*8.0629920959 (41010204); mode-dependent half-scale branch127C6D..94 (B).|
|4|Type|1281B9|BBEB2, BBEB3|raw type, internal variant remap and recalculation; exact branches U.|
|5|HPF|1281E4 ->127CC4|C0064..66|20+980*n (40F6EDDC,41A00000), filter helper uses 2*pi and 96000. (A argument; B coefficients).|

MCU type labels 0 Chorus,1 Chorus S,2 Chorus x3,3 Chorus x3 S,4 Detune,5 MidSide Dub. BBEAF is base phase increment (phase BBEAE). 1280D7..12813B invokes helpers128096 and127C5D again after rate/type work, so coefficient conversion is state-dependent. Type4/5 disable some GUI controls; do not assume normal periodic LFO for all six modes. Exact mode remap, rounding, sample delay line scaling and waveform consumer remain to reconstruct.

## 3. Flanger (ID13) and Phaser (ID6)

| FL pos | Control | SW | DM | Law |
|---:|---|---|---|---|
|0|Mix|1283E0|BD6EF/F0|common mix A|
|1|LFO|12840E|BD6EE|raw enum A; waveform U|
|2|Rate|128418|BCEDD|0.0002*S, pow/div at12841C..440 A|
|3|Width|128446|BD6EC|1023*S, constant447FC000 and store128469 A|
|4|Delay|128471|BD6ED|unsigned conversion of v*8.0629920959, exact rounding B|
|5|Feedback|12848A|BCEDE|0.9*n (3BE836D4) A|
|6|HPF|128499 ->1281FB|C0072..74|20+980*n, helper 96000 A argument|
|7|Pre/Post|1284AE|B7998|raw selector A|

FL phase BCEDC, step BCEDD, audio helper128234. At 48k updates/s rate 0..9.6 Hz nominal. Width units and interpolation need audio-path decode. No fixed nonzero rate floor in this setter.

| PH pos | Control | SW | DM | Law |
|---:|---|---|---|---|
|0|Mix|12A1A4|E48F2/F3|common mix A|
|1|Rate|12A1D2|E48D4|0.0001*S (38D1B717) A|
|2|Center|12A200|E48D3|0.99*((127-v)/127)^0.1 (3F7D70A4, exponent3DCCCCCD supplied before dispatch) A algebra; not Hz|
|3|Width|12A22F|E48D2|n A|
|4|Feedback|12A23E|E48D1|0.9*sqrt(n), sqrt candidate12501D B|
|5|Stages|12A266|E48D5|integer add of 3 to value candidate (R2=3 from dispatch); MCU shows 2*v+4 (4..12). Exact loop/state relation B.|
|6|HPF|12A271 ->12A155|C00C4..C6|20+980*n A argument|
|7|Pre/Post|12A286|B7997|raw selector A|

PH phase E48D0, step E48D4, audio helper129FDB. Nominal rate 0..4.8 Hz at48k updates/s. Feedback differs from FL (square-root vs linear). [Earlier/later dual placement](audio-dataflow.md) established; exact filter all-pass sections and LFO shapes remain open. HPF helpers 127CC4/1281FB/12A155 use same three-coefficient pattern with 40C90FDB (2*pi), 47BB8000 (96000), divide and arithmetic; do not label effective cutoff until actual processing and coefficient recurrence are checked.

## 4. EQ (IDs9,22), Presence and Master EQ

ID9:
| Pos | Control | SW | State / helper |
|---:|---|---|---|
|0..4|Band gain|1295B1/5D2/5DF/5EC/5F9|raw BD780..784 then1293DA, subtract15 at129415, v-15 gain parameter. GUI 0..30.|
|5|HPF|129606 ->128F2B|20+980*n, coefficients C004C..4E|
|6|LPF|12961A ->128F55|1000+19000*(1-n)^2, C0048..4A|
|7|Presence (AMP UI)|129651 ->128F7F|gain-like v*0.244094491 (3E79F3E8), helper also 6000,0.3, coefficients C0090 group; exact transfer B|
|8|Master low gain|129671|v-24, complex pow/trig/sqrt and divisions, writes C0096..9A; full shelf math U|
|9|Master mid gain|129719 ->12906A|v-24, BD7C5, BD7CD frequency, Q-like0.71, C009B group B|
|10|Master mid frequency|12973C ->12953D|two successive bytes sent to same position, BD744 pending flag, BD745 assembled, BD7CD current; helper12906A on second byte A|
|11|Master high gain|129747 ->128F7F|v-24, helper frequency/Q and C00A0 group; full shelf math U|
|12|Pre/Post|129761|B78DA A|

1293DA computes v-15 and calls pow candidate with F4=10 and normalized exponent (0.025 literal at129421), suggesting 10^(gain_dB/40) for peaking coefficient intermediate. Complete biquad arithmetic in1293DA/128F7F/12906A not yet transcribed. Do not substitute RBJ cookbook merely because parameters resemble it. EQ HPF/LPF argument laws independently match STM32 eq_bitmap.cc; actual recurrence and cutoff still open.

ID22 F0..4: sign-extend wire byte (023E 1012 0022, FEXT SE) at12977F/79D/7BB/7DB/7FB. Initial integer base table BD732..736 = {120,360,800,2000,6000}. Steps {1,1,2,10,50}; addition/multiply then FLOAT, stores BD738..73C. Q0..4 cases12981D/84C/87B/8AA/8D9, signed byte, compare30, 0.01 and 0.7 literals, alternate branch offset -20 and multiplier0.1. Stores BD73E..742. Both formulas independently confirmed in STM32 eq_bitmap.cc (UI uses 0.701/0.001 display rounding bias; DSP uses exact float 0.7/0.1 without those biases).
```
f[b] = base[b] + step[b]*signed_offset;
Q = signed_offset <= 30 ? 0.7 + 0.01*signed_offset : 0.1*(signed_offset-20);
```
Do not treat signed EQ parameters as 0..127 controls. GUI limits are not reproduced here. Frequency/Q laws A; actual gain, Q, filter coefficient transfer and master shelf response still B/U.

## 5. Reverb (ID7)

| Pos | Control | SW | State / conversion |
|---:|---|---|---|
|0|Mix|12B1B3|raw B7956; 80A2F2 =0.1*min(1,(v/63)^2), A|
|1|Type|12B1F9 ->12B42B|782669 raw, mode-dependent configuration; 7 MCU types Default/Hall/Room/Plate/Spring/Gate/Reverse; mapping to internal structures U|
|2|Time|12B20E|call12AAEC (v), sqrt-normalized v ->80A400 at12B236, call12CAA7; decay/RT60 mapping U|
|3|Size|12B24B|power exponent0.5, 80*sqrt(n)+24 then TRUNC ->12AC88; extra state782667 and 80A404=0.3+5.7*S, call12B42B; exact size/layout B|
|4|Damping|12B2CC|nonlinear power0.2, scale115 (42E60000), helper12AB60; 80A402/403 complementary normalized pair candidate; full law and meaning B|
|5|LPF|12B31B ->128EAD|1000+19000*(1-n)^2, A helper argument|
|6|HPF|12B35A ->128E83|20+980*S, A helper argument|
|7|Detune|12B395|C012C, multiply 34D35DD3=3.937007875e-7, add33D6BF95=1e-7; phase/control increment candidate A algebra|
|8|Diffusion|12B3AC|80A401, (127-v)*3BB49C6C=0.7*(1-n), A|
|9|Predelay|12B3C8|78668B (0078 668B), unsigned conversion 129*v; exact delay time unit B|
|10|Tail|12B3DD|78266A boolean A|
|11|unknown extra case|12B3FD|78266E raw; consumer12AF2A, U semantic|
|12|unknown extra case|12B40B|80A2F4 raw; consumer12B00E, U semantic|

Reverb wet target is 0.1, not final wet gain or output level; ISR/foreground has additional gain state80A2F1 and network gains. The 7 types branch into nested configuration12B42B and table80A405; not a single generic algorithm. Size, detune and damping have extra state-dependent operations; exclude incomplete formulas from executable reference. Foreground candidate12ACB7 and D7EC/EF inputs as in audio-dataflow. No physical reverb time, diffusion topology or full decay transfer claimed.

## 6. Early Reflections (ID17)

Conditional setter12797E: pos0 ->1279CC compare63, raw B7965 at1279D3, wet target BE84 = min(1,(v/63)^2) via1279D6 unity or pow/div1279E3..127A0B. Pos1 branch12799B starts integer square; constant39863FDC (~0.0002560605062), offset0.3, BEAC store1279B0. Candidate size scale 0.3+4.13*S (B; parallel operands/casts to finish). Stage4D correction: B7E58 contains 30 initialized tap words, bit/word-exact against U2 early_ind_def; 1279B6 encodes LCNTR=37 and relative endpoint9, not 9 entries. The following 7 source words are initially zero, runtime padding/state remains open. See [Ultima cross-reference](ultima-cross-reference.md#1-exact-data-comparisons--performed-on-actual-repositories). Foreground12790D calls127628 and uses BE84/85. No invented ER tap times or topology.

## 7. Cabinet and Power Amp

CAB ID3:
| Pos | MCU control | SW | Result |
|---:|---|---|---|
|0|IR1 volume|126BC8|B7B0C=n^2, store126BE9 A|
|1|IR1 pan|126BF3|immediate return, no-op in this runtime table|
|2|IR1 delay|126BFA|immediate return|
|3|IR2 volume|126C01|immediate return|
|4|IR2 pan|126C08|immediate return|
|5|IR2 delay|126BEC|shared return sequence|

This is MONO LDR, not dual/stereo firmware. Do not infer support from MCU common enum. Dedicated CAB_DRY_MUTE ID16 sets B78EE/B78EF at125B58..83, CAB_CONFIG ID27 stores whole packed R4 to B78D2 at125C36; actual route state and IR transfer are still open.

AMP ID11:
- Master position0 at126AEB: power normalization, B7B08=0.23287685215473175+3*S (literal3E6E7745), B7B0B=0.3+0.7*(1-n)^2 computed using R14=127-v. Stores126B15/126B48. A algebra; gain compensation role inferred from audio multiplications.
- Level position2 at126AD9: B7B09=0.2+0.8*n (3BCE69A0,3E4CCCCD), store126AE1. Presence is EQ ID9 position7, not ID11.
- AMP_TYPE ID23: [22 coefficient blocks and Flat](amp-type-tables.md); original table data, type branches and special scaling, separate from nonlinear amplifier sample algorithm.

## 8. Preamp (ID26)

|Pos|Control|SW|State / result|
|---:|---|---|---|
|0|Gain|12992B|BD746=1+5*n (3D214285)|
|1|Volume|12993A|BD747=n|
|2|reserved PREAMP_0|12992F|shared function epilogue, no separate store; MCU descriptor NOT_SEND_POS|
|3|Low|12994D|branch around v=63; helper12906A, C00A6 group; constants 78,0.3016,12 or7 gain-like terms; full piecewise coefficient args B/U|
|4|Mid|1299B4|two branches; helper12906A C00BA/BF groups; constants460,604,800,0.49/1.1 etc.; full piecewise arguments B/U|
|5|High|129A40|two branches; helpers128F7F/12906A C00AB/B0/B5 groups, frequency constants6000,602,1920 etc.; complete tone-stack coefficient math U|

Gain/volume A. Tone controls do not reduce to a single generic three-band EQ: multiple helper calls per parameter in Mid/High. Preserve case-specific constants and reconstruct branch operands during full filter-helper decode. No generic amp model added.

## 9. Gate (ID28) and Compressor (ID29)

Gate conditional setter126F3F:
|Pos|Control|SW path|Converted argument to126DDD|DM state|
|---:|---|---|---|---|
|0|Threshold|126F7F|integer trunc(-(17+70*(1-n))) dB-like|7E53 raw transformed, 7E4B derived|
|1|Attack|126F70|10*v+1|7E55,7E4D|
|2|Decay|126F60|10*v+10|7E56,7E4F|

A local arithmetic, B units/rounding and final response. Helper126DDD: threshold converts with 3DEBC8E3=ln(10)/20 then124F93 exp candidate (7E4B). Attack/decay helpers divide1000 by product with B7E4E initialized48000, suggesting linear ramp increments, not standard exponential smoothing. User-facing threshold -87..-17 before truncation, controls span1..1271 and10..1280. Gate processing candidate126E83, B790D enable.

Compressor ID29: five wire positions with common helper126C74 table B7E15..19. Input R4 parameter index, R8 converted argument; helper uses common defaults, per-parameter side effects.
|Pos|Control|SW case / helper case|Evidence|
|---:|---|---|---|
|0|Threshold|126FBF ->126C95|candidate -24-36*sqrt(n), integer conversion at126FE3 before helper, raw B7E42/24; helper computes log/exp-related state7E26/2B/2C/2D|
|1|Ratio|126FF6 ->126CE2|Rmakeup=7+120*n (B7E28), slope=1-n (B7E0D), raw B7E40. Stage4D source/literal/store match.|
|2|Volume|127008 ->126D00|v*3E214285 (20/127), unsigned conversion -> B7E41; actual makeup gain helper B|
|3|Attack|12701A ->126D0D|exp(-1000/(48000*(0.5+17*n))) -> B7E48, U2 source and CP literals match; original exp precision open.|
|4|Knee|12702C ->126D31|Stage4D correction: Release coefficient exp(-1000/(48000*(100+1000*n))) -> B7E49. Constants reused from126C8D/90 (1000/127,100). MCU name KNEE retained; audio consumes alongside attack.|

Threshold sqrt helper B as in Tremolo, no original comparison. Compressor audio126D79 reads B7E48/B7E49 attack/release; exact detector, makeup/offset and legacy math open. [Source-assisted update](ultima-cross-reference.md#3-gate-and-compressor). Do not invent compressor using textbook dB curve. A key observation: several dynamics parameters produce actual rate coefficients rather than raw milliseconds; full helper reconstruction is essential.

## 10. Resonance Filter (ID30)

|Pos|Control|SW|DM state / law|
|---:|---|---|---|
|0|Mix|129DF1|BD7E1/E2 common mix A|
|1|Filter type|129E1F|BD74C raw (MCU LPF/HPF/BPF) A|
|2|Modulation type|129E29|BD74B raw (LFO/Dyn/Ext) A|
|3|Rate|129E33|BD748=1e-6+0.0003*S A, same rate law as Tremolo|
|4|LPF|129E66|BD7DD=0.001+0.02*n (3925214D,3A83126F) A internal units|
|5|HPF|129E79|BD7DC=0.02+0.24*n (3AF7B1F3,3CA3D70A) A|
|6|Resonance|129E8C|BD749=0.1+0.8*n A|
|7|Dyn threshold|129E9F|BD7E0=0.1+8*n (3D810204,3DCCCCCD) A|
|8|Dyn attack|129EB2|BD7DE, t=0.0001+0.05*n, 48000*t, -1/div then124F93 -> exp(-1/(48000*t)) candidate B|
|9|Dyn release|129ED9|BD7DF, t=0.01+n, same helper pattern B|
|10|Volume|129F00|BD74A=0.5+2*n A|
|11|Ext|129F13|BD7CF=0.5*n A|
|12|LFO type|129F22|BD7E6 raw A|
|13|Time high byte|129F2C|BD7E9=v<<8 A|
|14|Time low byte|129F39|BD7E9 assembled, BD748=(1/48)/ms A|

Nominal LFO 0.048..14.448 Hz at48k updates/s, TAP and Rate replace same increment. LPF/HPF internal coefficients are not literal cutoff Hz. Actual resonance topology, saturation, dynamic detector and waveform math open. Foreground shared helper/tempo routing previously identified; no change to MCU.

## 11. Volume and module-wide controls

ID1 PRESET_VOLUME case125AA5 -> B78DE, ID19 MASTER case125B91 -> B78DC, ID21 expression/master volume control case125BBE -> B78DD: common normalized square candidate n^2, using pow normalization, stores125AC8/125BBA/125BE6. MCU preset/accessor and ADC use these commands. ID1 argument extraction in predispatch needs final audit (R2 float), other two explicitly extract low byte. ID4 writes indexed enable array B7902; 15 enabled-module positions from MCU; actual bypass/ramp/tails remain in audio state machine. ID24 DSP_RUN extracts bit0 -> B78F0 (125BFF); ID25 SPDIF chooses SRU source at2444; ID31 MUTE shares complex preset apply path125510, not just scalar mute; ID32 global tempo mapped in Delay doc. No new protocol implementation.

## 12. Isolated reference and test

legacy_remaining_controls.h (historical reference; not retained in dev: `../../sharc-cces/source/legacy_modules/legacy_remaining_controls.h`) contains a selected algebraic subset, including common laws also applicable to Chorus/Cabinet/ER. No DSP filtering, IR copy, parameter state machine, ambiguous type modes, tone-stack or complex coefficient helper implemented. All 128 unsigned values for 32 scalar/pair component checks, plus 605 signed-band frequency checks and 161 signed Q checks. Threshold arguments are before integer truncation. No claim exact GUI signed range. Test used actual local C compiler:
```sh
cc -std=c99 -O2 -Wall -Wextra -Werror -ffp-contract=off -Isharc-cces/source/legacy_modules sharc-cces/tests/test_legacy_remaining_controls.c -lm -o /tmp/test_legacy_remaining_controls
/tmp/test_legacy_remaining_controls
# PASS: 4862 algebraic checks
```
Git blobs verified against compiled text: header fb31375524ead4dcf3ca364a02bbb4c349559ca4; test 0f24bb38fb91dce3d04947768730bf4af822f3a8. Relative tolerance 3e-6 with floor scale1e-4; verifies our algebra against double formula and exact integer checks. It is not a test of original LDR, CCES or audio behavior. No production includes/build changes.

## 13. Coverage and remaining work

All remaining module families received a parameter-level pass; not all parameters are completely mathematically reconstructed. Every current known MCU position for these families is either a formula, raw store, helper anchor, or explicitly marked unresolved. Do not mark stage4 fully complete: major remaining work is complete shared math/filter helpers (especially EQ and Preamp), dynamics ratio/knee, Chorus mode-dependent scaling, Reverb time/size/damping/type and unknown11/12, ER tap scaling, exact amp coefficient copy/acceleration and startup state. Then stage5 full CFG/dataflow. Noncritical IRQ/I2S questions remain deferred. No target test or production changes.

## Stage 4D — source-assisted refinements

See [Ultima cross-reference](ultima-cross-reference.md) for precise matched tables, common first-order HPF/LPF coefficient law and Gate model; strongly matching preamp tone arguments and amp/output nonlinearities; Compressor position4 Release not static Knee. U2 Q, gain, mix, timing and routing differences must not overwrite CP-specific laws. Reverb11/12 remain unresolved. The earlier stage4C reference remains a partial algebraic subset, with new independently tested header legacy_filter_dynamics.h.

## Stage 4E refinement

[BiQuad/dynamics](biquad-dynamics-reconstruction.md): peaking helper math and reversed coefficient storage, low shelf120Hz slope0.71, six Preamp tone argument branches, Compressor recurrence and makeup0.007, Amp/output static clip. Partial C reference host PASS25640, no original comparison. Exact legacy math, filter recurrence state ordering and routing remain open.

## Stage7A refinement

[Modulation and ER](modulation-er-reconstruction.md) recovers FL/PH sample cores, single FL interpolated tap and 2048 ring, actual Phaser 4+wire stage count versus GUI4+2*v, ER 30-tap network with 3 diffusers and output taps. Actual limited original-VISA comparison for ER: 236 instructions, 10 states, max output error 5.6324376052074854e-8. C host PASS3935. FL/PH source-assisted only; no target execution.

Stage7H: [Delay/Reverb half-rate runtime and control completion](time-runtime.md). Default negative gain and exact line layout, Delay phase/hold and compensated D2, ordinary/override wet and Tails transitions, isolated combined C runtime. Reduced original-window checks and host PASS461249. Tail wire0=On; nonzero=Off. Original 48k return/send, final mix, full command adapter and target precision remain open.

Stage7I: [Delay/Reverb 48k return and wire adapters](time-return.md). Exact 64-word FIR table and held-sample return; cascaded HPF/LPF, dry law, sends and independent Delay wet branch in final mix. Connected ID7/ID8 reference ports, reduced window verification and host PASS4496. Full target scheduler/boot and raw mode/ramp producers remain open.


Stage7J: [ER port / shared time-effect routing](er-port-reconstruction.md). Connected ID17 Mix/Size, FIR-only stereo return, actual disabled-foreground gating, dry/mix and B78D8 ramp. Corrected ER and Reverb send: each input adds both Delay return slots, final sum remains channel-local. Original restricted windows 56 cases max abs error 0. Updated compute model, host test source extended (new host build not run here). No production/NAM/STM32 changes.

Stage7L: [Chorus normal modes](chorus-reconstruction.md). Four of six wire modes (internal1..4), exact restricted original sample comparisons 24 states / 49152 ring cells, 108 type-dependent control comparisons with normalization inputs explicit. C reference and test source added, new C build not run here. Detune/MidSide Dub remain open. Budget and SDRAM allowance updated. Later split header-only references into module-specific .c/.h without changing math, per owner.

Stage7M: [Chorus completion](chorus-reconstruction.md#stage7m--completion-of-detune-and-midside-dub), all six modes C reference. Detune four weighted interpolated taps and read-only sqrt window; MidSide fixed cascade and retained C0061 offset. 44 original sample states, 114688 ring/window cells, 108 controls, 2048 startup window values, zero error for compared states. C host source extended, not compiled here. Budget updated; no production/target changes. Next Tremolo/RF.

Stage7O: [Resonance Filter](resonance-filter-reconstruction.md), executable C core LPF/HPF/BPF, LFO Tri/Rand variants, Dyn and Ext, all15 wire controls. 216 original states/3672 comparisons max5.96e-8, 69 random-refresh calls with supplied synthetic RNG words; exact legacy rand sequence unresolved (explicit callback). C host PASS1523 normal and ASan/UBSan, exact local header/test and used dependency helpers; no full repo/target build. Correct Lo freq minimum .001, original negative dry term and signed detector retained. Budget100–180/45–100 C/optimized per frame, RNG refresh extra. Next exact RNG then dynamics/amp/preamp/EQ/Cab integration. No production changes.

Stage7P: [Gate and Compressor](dynamics-port-reconstruction.md), full valid-wire adapters and existing sample kernels, 720 Gate states/2880 checks and210 CM states/420 checks max0 (CM log/exp abstracted), C host+sanitizers PASS1808 exact new local source copies + used identical helper definitions. Gate detector advances during ordinary bypass, reopening can leave negative gain (preserve, flag for production decision). CM pos4 Release, bypass freezes envelope. Estimates unchanged18–40/8–18 and190–560/75–195 C/optimized. Next RF RNG and EQ/Preamp/PA/Cab, no production changes.

Stage7R: [Preamp nonlinear and Amp bank selection](preamp-port-reconstruction.md): six DF-II sections in memory order, input Gain, asymmetric clipping (positive .21697 / negative -.7117 threshold), output Volume and monitor; 84 original states/168 comparisons max0 (division abstracted), ID26 adapter. All23 ID23 bank cases checked including 2048 scaled words (types2/3 all1.5) and Flat no-copy; 23552 word comparisons exact. C test source not compiled. PA/cab full route, Master/Presence, exact RNG remain open. Rough Preamp135–300/55–120 cycles, no detailed budget recalculation.
