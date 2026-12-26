# Legacy MONO Delay — stage 4, parameter laws and half-rate processing

> Historical MONO firmware research, not a current implementation guide. Old research source paths, scripts, build commands and test results below describe the original investigation only; those files are not retained in dev. Maintained code and runnable tests: [effect-library](../../sharc-cces/effect-library/README.md). Current decisions: [library-decisions.md](library-decisions.md). Numerical estimates are not target measurements.

2026-12-25. Original LDR blob 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6. SW = short-word program address, DM = normal-word data address. Targeted manual decode, not full CFG or CCES execution. Sources: [STM32 delay_setters.h](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/accessors/delay_setters.h), [delay_setters.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/accessors/delay_setters.cc), [system.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/system.cc), [system.h](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/system.h), [GUI](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/gui/menus/modulesmenu/guimodules.cc), [SLEIGH](https://github.com/roblg/ghidra-sharc/blob/main/data/languages/sharc214xx.sinc), [ADI SHARC Programming Reference rev2.4](https://www.analog.com/media/en/dsp-documentation/processor-manuals/ADSP-2136x_2137x_214xx_pgr_rev2.4.pdf), LEFTZ flags 11-82. Critical: LEFTZ sets SV iff result=32, i.e. operand zero; NOT SV tests nonzero. SLEIGH flag simplifications are not enough to emulate this idiom. Relative branches use signed displacement from current SW; respect delayed slots.

## 1. Command table and conversion

ID8 -> 127338, DM 77263D..77264A, 14 cases; upper byte value, low byte position. ID4 enable index3 is B7905. Below n=v/127, valid MCU values 0..127. Algebraic reference, not exact legacy libm rounding. Table positions are not effect processing order.

| Position | MCU control / preset offset | SW case | DM result | Law / evidence |
|---:|---|---|---|---|
| 0 | Mix / 67 | 12735A | B7945, 78265F | raw v, wet1=min(1,(v/63)^2) |
| 1 | Feedback / 68 | 12739C | 77262E | v*0.007874015718698502 |
| 2 | LPF / 69 | 1273AD | 77263C, C0058..5A | enable=v!=0; helper frequency arg=1000+19000*(1-n)^2 |
| 3 | HPF / 70 | 1273F9 | 77263B, C005C..5E | enable=v!=0; helper frequency arg=20+980*n^2 |
| 4 | Pan1 / 71 | 127440 | 772635/772637 | a=min(1,v/63), b=min(1,(127-v)/63) |
| 5 | D2 Vol / 72 | 127485 | 772630 | v*0.007874015718698502 |
| 6 | Pan2 / 73 | 127496 | 772636/772638 | same law as Pan1 |
| 7 | D->D2 / 74 | 1274DB | 782665, 772632 | raw offset; approximately trunc(time_ticks*n), compensated float normalization, exact trunc/round open |
| 8 | D_Mod / 75 | 12751A | 772633 | 510*n^2, internal modulation amount (units not yet proven) |
| 9 | M_Rate / 76 | 12754A | 772634 | 1e-5+0.0002*n^2, phase increment |
| 10 | Direction / 77 | 12757F | 782660 | raw value, MCU 0 Forward/1 Reverse |
| 11 | TIME_LO / 147 (actually high) | 12758B | 772631, 782661 | v<<8, pending time change |
| 12 | TIME_HI / 148 (actually low) | 12759D | 772631/32, 782654/61 | assemble ms; N=24*ms; recalc offset; clear/reset paths |
| 13 | Tail / 159 | 12760C | 772639 | boolean v!=0 |

Delay TAP subdivision is MCU preset offset128, not a DSP position. System::setDelayTime divides quarter interval by one of {1,1.5,2,3,4,0.5}, rounds, sends high/low bytes. BPM mode has additional MCU lookup/quantization. Do not copy UI naming LO/HI into byte order.

### Evidence for algebra

- Mix: 127338 dispatch compares v with 63 before case; 12735A stores raw B7945; 12735D LE -> 12736C, else 127360 stores 1.0. Two calls to power candidate 124BC1 with exponent2 at 12736F/12737E and denominator63^2; delayed relative divider at 127387 with numerator1; 127390 multiply; 127392 store. Same high-level normalization pattern as Tremolo.
- Feedback and Vol2: 12739C/127485 float conversion, 3C010204 literal (1/127), CF21 and store at 1273A3/12748C.
- LPF: 1273AD `01a8 8210` LEFTZ(R1); 1273B2 SV branch for zero; 1273B8 flag1 in delayed path, 1273BC flag0 path. 1273C0 loads 127, 1273C3 subtracts value; powers and divider at 1273C5/1273D2/1273DB. 46947000=19000, 447A0000=1000. 1273E9 calls helper 12703E. Its outputs C0058..5A are read in delay filter path 12728C..1272B4, flag read 127285.
- HPF: same flag logic 1273F9..12740A, direct v normalization, 44750000=980, 41A00000=20. Call 127075 at 127430. C005C..5E used at 127260..127284, flag read127255. Both helpers include 2*pi (40C90FDB) and 48000 (473B8000), division helper and subsequent 128F01/128ED7 calls. Not yet reconstructed complete filter transfer functions or actual cutoff at half-rate; above frequencies are helper arguments, not measured cutoff.
- Pan1: 127442 COMPU(v,63), 127447 GE -> unity on first output; lower values FLOAT*3C820821 (1/63) at 127451/127452. 12745E LE -> second unity, else subtract from127 and multiply at 127470/127471. Pan2 same instructions 127496..1274D8. Both 63 and64 give unity on both internal gains. No constant-power pan law. Physical L/R mapping still to trace.
- Offset: 1274DB..127510 and 1275A4..1275E0 use FLOAT, 1/127, MANT, residual correction and unsigned conversion. State N/offset relation is strong, exact integer rounding and direction-specific tap behavior open, excluded from C reference.
- Modulation amount: 12751A/12754A power normalization similar to Mix but denom127^2; 12753D 43FF0000=510, store127540. Rate constants 3951B717=0.0002, 3727C5AC=1e-5, store127575. LFO phase accum 782655 read1270D4, phase increment772634 at1270D7, add and wrap; modulation amount 772633 multiplies table lookup in 127109..127118 and writes 782663. At 24k updates/sec, nominal LFO 0.24..5.04 Hz. Exact table shape, interpolation, modulation units and legacy float rounding remain open.
- Direction raw store127581, used12724B; time update 1275B0 multiply24, store1275B1; offset computed again. 1275D9 LEFTZ of direction, NOT SV delayed branch1275DB->1275F0 clears 65536 words at 77264C via 124BAB; other path resets 782654/782661. Tail boolean LEFTZ at12760C, flag stores127614/12761E. Runtime enable/tail state includes 77262F/77263A, linear increments/decrements 0.001 and 0.01 at 12715E/127188/1271B0 vicinity; exact ramp directions and reset sequence need further trace.

Dry gain in enabled route: audio ISR 1263EC tests enable B7905 (LEFTZ); delayed branch1263F4->12677E loads raw B7945 and subtracts from R14. R14=127 and R15=64 loaded along upstream 126378/126382 path. At12677E compare remainder with R15, branch GT to unity, else square*39800000 (=1/4096), store78265E and return126402. Thus candidate dry=min(1,((127-v)/64)^2) on this path. Disabled branch writes unity. Need verify R14/R15 on all paths before adding dry law to header.

## 2. Delay foreground tick and memory

This explains why Delay uses 24 samples/ms, not 48. Audio ISR B78E5 toggles modulo2 (126999 load, C522 increment, 12699D store, 1269A3 `023e 0010 4022` FEXT bit0 length1, 1269A6 store). When B78E5=0, 126326 NOT SV branch not taken and ISR copies B7E06/07 into D7EA/ED at12632C/126332. 1264AB..1264B8 similarly sets B78F1=1 only on that parity, stores further D7EC/EF inputs at1264CA/1264CD. Foreground 125ECB reads flag, clears125EE9, calls12AA5E. Its first call 12AA64->1270AB receives addresses D7EA and D7ED; function uses all Delay-specific state and writes back through pointers (including127317/127319). Return values are published D7F0/F3 at12AA78/12AA7B. Thus foreground Delay DSP is nominally 24 kHz with 48 kHz audio frame ISR. No assumption of exact scheduling under SPI load; missed flag/latency behavior not measured.

Delay memory region DM 77264C..78264B = 65536 words. LDR zero record starts77264C count0xFFFA, two initialized zero words782646/47, remaining four zero words782648..4B complete region before state78264C. Explicit 65536-word clear1275F0..1275F8 and1271C5..1271CD; read/write paths1271D7..127337 use base77264C. Strong evidence ring allocation size, actual interpolation/index/reverse arithmetic not yet fully decoded. 65536/24000=2.7306667 seconds; MCU maximum2730 ms gives N=65520, matching this allocation. Delay is not just a 48k sample buffer. External SDRAM data occupy ~256 KiB for this region.

## 3. Global tempo

ID32 case125C64 stores whole R4 argument to DM660005 (not only a BPM number). MCU System::setStartupValues, TapTempo and tempo_setter send parameter=type (0 preset,1 global,2 global MIDI), value=GLOBAL_TAP_TIME in 8-ms units. MCU separately calls setDelayTime/setTremoloTime/setMoogTime to send actual per-module times. During preset load, read660005 at125814/125873, LEFTZ and SV/NOT SV branches: nonzero skips some preset-time handling; zero path12587C->1258A4 loads saved Delay time bytes B7996/B7995 and calls ID8 setter positions11/12. At125972..125977 nonzero similarly bypasses a preset Tremolo setter path; zero path12597A..125985 applies B795E to ID10 position1. 1258F8..125913 reads packed value and calls RF setter129DD1 with masked high byte and shifted field; detailed RF/global time branch semantics still open. Do not assume DSP independently computes all tempo subdivisions; MCU does so explicitly. No change to protocol.

## 4. Host algebraic reference

Header legacy_delay_control.h (historical reference; not retained in dev: `../../sharc-cces/source/legacy_modules/legacy_delay_control.h`) and host-only test. Reference covers eight scalar laws plus two pan gains (9 comparisons because pan shares one law and wet/feedback are separately compared), time conversion, no Delay DSP buffer, interpolation, filters, state or runtime side effects. Header-only isolation follows existing Tremolo reference; no changes to CCES project or production includes.

```sh
cc -std=c99 -O2 -Wall -Wextra -Werror -ffp-contract=off -Isharc-cces/source/legacy_modules sharc-cces/tests/test_legacy_delay_control.c -lm -o /tmp/test_legacy_delay_control
/tmp/test_legacy_delay_control
```

Actual host check on identical text: PASS 128 UI values x9 comparisons, 2730 times x2, endpoint/center/buffer assertions. Max absolute error across mixed units 0.00191025773 (not meaningful as a single audio error bound; per-law tolerances in test). Git blobs f22d3e96a4a3d0cd79af9686356fea71ad9188d3 (header), c06fcaf2cd4d72566851a1d5a8aa7b3bb653c839 (test). These tests check algebra against independent double equations, not legacy LDR execution or target equivalence. No CCES build or hardware test.

## 5. Next

Reconstruct complete modulation/filter math, ring index and reverse behavior during per-module work. [Nested case map](parameter-case-map.md) and [audio dataflow anchors](audio-dataflow.md) give the next steps. Stage4 remains active; do not claim a full Delay implementation.

## Stage7B sample trace

[Delay core reconstruction](delay-core-reconstruction.md) supersedes the earlier lack of ring/interpolation/reverse mapping: active N modulus, two fractional taps, three reverse fades, separate HPF/LPF state writing the same feedback variable (LPF overwrites HPF when both enabled), output/feedback and cursor/enable anchors. Static decode; no complete state machine or new executable reference yet.

Stage7C: [sample core and owner correction](delay-core-reconstruction.md). HPF→LPF now required in reconstructed feedback; original overwrite diagnostic only. Restricted LDR comparison 40 cases, max3.10e-8 with abstract modulo; C core both modes PASS34536 with ASan/UBSan. Wrapper/phase open.

Stage7H: [Delay/Reverb half-rate runtime and control completion](time-runtime.md). Default negative gain and exact line layout, Delay phase/hold and compensated D2, ordinary/override wet and Tails transitions, isolated combined C runtime. Reduced original-window checks and host PASS461249. Tail wire0=On; nonzero=Off. Original 48k return/send, final mix, full command adapter and target precision remain open.

Stage7I: [Delay/Reverb 48k return and wire adapters](time-return.md). Exact 64-word FIR table and held-sample return; cascaded HPF/LPF, dry law, sends and independent Delay wet branch in final mix. Connected ID7/ID8 reference ports, reduced window verification and host PASS4496. Full target scheduler/boot and raw mode/ramp producers remain open.
