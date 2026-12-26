# Legacy MONO FIR, IR transport and ordinary-route stage boundaries

> Historical MONO firmware research, not a current implementation guide. Old research source paths, scripts, build commands and test results below describe the original investigation only; those files are not retained in dev. Maintained code and runnable tests: [effect-library](../../sharc-cces/effect-library/README.md). Current decisions: [library-decisions.md](library-decisions.md). Numerical estimates are not target measurements.

2026-12-25. Original LDR Git blob 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6. SW = short-word program address; DM = normal-word data address. Direct LDR tag4 extraction plus local VISA dataflow decode. No full CFG, target execution, timing measurement or new production implementation. See [amp banks](amp-type-tables.md), [audio dataflow](audio-dataflow.md), [biquad/dynamics](biquad-dynamics-reconstruction.md).

Register/descriptor field interpretation follows ADSP-214xx Hardware Reference Manual, [FIR accelerator chapter](https://www.analog.com/media/en/dsp-documentation/processor-manuals/ADSP-214xx_hwr_rev1.1.pdf), FIRCTL1/FIRCTL2 and FIR DMA chaining, not SPORT DMA descriptor layout.

## 1. Three FIR accelerator channels

The initialized descriptors each contain 13 words, followed by padding before the next descriptor. Direct extraction:

| Offset / register | A primary DM E0000 | B amp DM E000E | C auxiliary DM E001C |
|---|---:|---:|---:|
| 0 CP, before runtime setup | 0 | 0 | 0 |
| 1 CCFIR | 1000 | 400 | 1000 |
| 2 CMFIR | FFFFFFFF | FFFFFFFF | FFFFFFFF |
| 3 CIFIR | E206F | E48CF | E409F |
| 4 OBFIR | E1058 | E44B8 | E3088 |
| 5 OCFIR | 18 | 18 | 18 |
| 6 OMFIR | 1 | 1 | 1 |
| 7 OIFIR | E1058 | E44B8 | E3088 |
| 8 IBFIR | E0040 | E40A0 | E2070 |
| 9 ICFIR | 1017 | 417 | 1017 |
| 10 IMFIR | 1 | 1 | 1 |
| 11 IIFIR | E0040 | E40A0 | E2070 |
| 12 FIRCTL2 | 5CFFF | 5C3FF | 5CFFF |

All numbers hexadecimal. FIRCTL2 tap count low 12 bits plus one: 4096/1024/4096. Window field bits 14..23 plus one: 24 samples. Input counts are N+23, output count 24, modifier +1; coefficients modifier -1 and starting index at the high end of each bank. Physical memory:

| Channel | Input ring (inclusive) | Output | Coefficients |
|---|---|---|---|
| A | E0040..E1056 (4119) | E1058..E106F (24) | E1070..E206F (4096) |
| B | E40A0..E44B6 (1047) | E44B8..E44CF (24) | E44D0..E48CF (1024) |
| C | E2070..E3086 (4119) | E3088..E309F (24) | E30A0..E409F (4096) |

127C2A..127C3C writes CP A=E0028 (C descriptor last word), B=E000C (A), C=E001A (B). 127C3D..127C46 masks DM2001 with FFF9FFFF; selects FIR accelerator configuration. 127C4B..127C59 writes CPFIR DM501C=6000C (A last-word chain pointer in internal-memory encoding), FIRCTL1 DM5000=0105. The register fields support enabled, DMA chaining, three channels, not a continuous auto-iteration request. Intended chain A->C->B->A, three channel operations per start. Actual completion/pointer reset at restart not observed. FIRCTL1 reset and restart at 126090..126097. No registered FIR-specific ISR identified in previous analysis. No measured completion time or overrun proof.

N=9216 taps across three channels; 24*9216=221184 MAC/block, 0.5 ms/block at nominal 48 kHz, 442368000 MAC/s ideal direct-FIR arithmetic count. Not an accelerator benchmark, core-cycle count, or proof of timing headroom.

## 2. Audio ISR batch transfer

Block count DM B78D5 increments each nominal audio frame; 12600E loads 24, 126013 compares while reading raw ADC via DMA pointer, 126026 skips batch path if count !=24. Delay slots publish ADC B7E04 and cabinet input staging. Sample staging:
- 12601E..126021 B7E02 -> B7B40[index], amp input.
- 126023..12602C B7E03 -> B7B28[index], cabinet input.
- 12602E..12604F setup output addresses, rings, saved ring positions B78D3/B78D4, coefficient B7B0C=IR volume squared, float 0.5.
- 126051 starts DO loop for 24 samples ending 126086.

Within loop, ordering matters; parallel compute uses pre-instruction operand values:
| SW | Operation |
|---|---|
| 126054 | R12 = auxiliary FIR output (C), advance amp ring index temp |
| 12605D | R7 = new cabinet staging sample |
| 126060 | R9 = old primary input ring sample at overwrite position |
| 126065 | R10 = primary FIR output (A) |
| 126066 | load new amp staging sample; F12=F10+F12 (sum A+C) |
| 126069 | write old primary input sample into auxiliary ring at same index, compare primary index against 4119 |
| 126071 | read amp output B; F12=F12*0.5 |
| 126074 | write new cabinet sample to primary ring; F12=F12*F11 (IR volume) |
| 12607A | parallel store cabinet sum to B7B70 output staging and amp sample to B7B58 staging, compare amp index against1047 |
| 126080 | write new amp sample into amp ring |
| 126089 / 12608C | save ring positions B78D3/B78D4 |
| 126090..126098 | clear FIRCTL1, restart 0105, clear block count |

Both cabinet filters use the same source stream; auxiliary receives evicted samples from the primary input ring, not an independent ADC channel. The ring length is 4119, not4096. Effective delay between convolved outputs must be checked against accelerator IIFIR progression and the actual block staging/read indices: do not claim exact 4096 or 4119 overall impulse separation, delay-compensate, or assert bit-exact 8192-tap linear convolution without an impulse vector test. B7DF3 cabinet result (with fade) and B7DF4 amp result are consumed in sample paths below. The entire batch is a pipeline across blocks, not three calls in the per-sample serial DSP chain.

## 3. STM32 and SDRAM IR storage

[STM32 fs_browser.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/fs_browser.cc#L240-L311) checks RIFF, mono, 48000Hz; caps data length to CAB_DATA_SIZE*2 on MONO when cab_type!=CAB_CONFIG_STEREO, otherwise CAB_DATA_SIZE; zero fills and reads contiguous bytes from WAV offset44. CAB_DATA_SIZE=4096*3 in preset definitions. cabbrowsermenu.cpp passes buffer and buffer+CAB_DATA_SIZE into sendCab1Data. Thus ordinary MONO source is two contiguous halves of one up-to-8192-sample 24-bit IR (170.667 ms nominal length), not two independent channels. Do not extrapolate to other firmware variants or infer full WAV parser support.

Boot stream:
- 125DF6..125E26 polling RXS and reading 32-bit header, preset index extracted from low16; marker100 ends load.
- 125E29 computes preset offset <<13, 125E31 loop count 8192.
- 125E43..125E4B: signed arithmetic shift -8 on left-aligned signed PCM word, float conversion then multiply F8. F8 initialized 125DFA from 33FF8CF1 = 1.1899999918796311e-7 (literal 1.19e-7f); max positive PCM maps to ~0.99824423. Preserve this coefficient rather than 2^-23. Poll/READY interleaved with data writes.
- 125E5E preset offset <<9; 125E65 loop512, raw words copied into parameter region.
- DM 6A002C + 99*8192 =76602C, next +99*512 =77262C. Two IR banks per stored preset, 3,244,032 bytes of float IR storage; parameter bytes expanded to DM words, 202,752 bytes. These are geometry calculations, not independent allocator limits or proof of which headers are accepted.
- 125510 vicinity copies both 4096-word banks into active E1070 and E30A0; preset parameter application also uses internal working state. Do not conflate full 512-word backing storage with a single contiguous working-state copy.

Runtime primary transfer (ID2):
- Dispatch 125ACC waits for fade/ready state B78D9, B78F0 and starts stream state DM660006. 1259C8 reads stream flag; DM660007 is receive counter.
- 1259E0 writes preset/stream header state 77262C; thresholds 1000,2000 and terminal21FF correspond to primary4096, aux4096, then512 parameter words.
- 125A5A..125A7E auxiliary active write E30A0; 125A83..125AA0 primary active write E1070. Both use ASHIFT -8 and same float constant33FF8CF1, plus per-preset SDRAM 6A002C. 125A16..125A37 uses parameter base76602C, clears streaming flags and sets B78F0 at terminal. READY toggling uses RMW DM2461; see established SPI READY mapping.
- Current STM32 supports cabinet modes and separate ID18; legacy alternate-mode command routing and all invalid counter/header cases still open. Keep raw observed limits distinct from validated protocol bounds.

## 4. Ordinary-route pre/post boundaries

Earlier selector gates in [audio-dataflow](audio-dataflow.md) can now be placed relative to FIR, rather than only SW address order. In standard configuration route B78D2=0:
- Early EQ, Phaser, Flanger slots 12617A..1261B3 are before the nonlinear amp/FIR input. Phaser B7997, Flanger B7998, EQ B78DA select earlier/later branch. Preamp enable B790C at1261B4 reaches out-of-line branch; complete Preamp chain remains open.
- Amp enable/clip around 1261D8..126203; 126204 publishes B7E02 to amp FIR staging. 126207 retrieves B7DF4 (amp FIR result); Flat flag B78D6 and dry/alternate paths still require full CFG. Amp coefficients loaded by ID23, active E44D0.
- 126214..126233 cabinet-config/enable and dry gate B78EF; ordinary cabinet input B7E03 published at126230, B7DF3 cabinet result used at126233. Staging dataflow plus 24-frame loop prove these are distinct delayed FIR inputs/outputs.
- 126238..1262AC volume/filter operations, EQ selector 126279 and later EQ call route; additional EQ, HPF/LPF, Presence and master processing must not be collapsed into a single movable filter without tracing their enable gates.
- 1262D4/1262F8 late PH/FL slots consume B7E05-derived signal after amp/cabinet route, then stereo pair B7E06/07 feeds Chorus and foreground time effects. See previous stage for wet-return mix and final Tremolo placement.

Ordinary-route high-level picture: earlier selectable EQ/PH/FL -> Preamp/Amp processing and 1024 FIR -> Cabinet long IR -> later EQ/PH/FL and Chorus -> Delay/ER/Reverb shared wet paths -> Tremolo gain -> limiter/output. This is a dataflow summary, not a proven strictly serial list of every substage. Earlier RF/Gate/Compressor, exact master/Presence positions, alternate modes (B78D2=2/3/5), bypass latency, dry selection and tail mixing remain to trace. Do not apply reconstructed routing automatically to production/NAM.

## 5. Checks and next action

Actual LDR extraction in analysis workspace: 178884 bytes, 39930 initialized SW words. 29 assertions passed: all 3 descriptor coefficient counts/modifiers/indices, output layout, input layout, tap/window fields, region adjacency/nonoverlap checks (9 checks/channel), plus both SDRAM preset geometry equalities. This is static original-data verification, not executable simulation. No new reference code for accelerator because exact time alignment and restart semantics need additional evidence. Next highest-value work: FL/PH state and full EQ/Presence/master placement; ER/RV network and Delay tail states; independently trace block alignment using FIR impulse tests on target or equivalent simulator. See [plan](reconstruction-plan.md).
Owner planning decision: retain full 8192-tap Cabinet emulator with A2 Full using FIRA pipeline; validate split alignment, concurrent memory/DMA and target deadline. See [preset bank and accelerator plan](preset-memory.md) for 100 Full+IR slots in physical32 MiB SDRAM, active coefficients in SRAM, and IIRA candidates. No change to original preset geometry or protocol.

Stage7S: [Cabinet/PA ordinary route and FIR software exchange](fir-exchange-reconstruction.md). ID11/3 adapters, PA enabled Master→clip→Level→compensation, Flat selects current stage vs delayed FIR; cabinet enabled updates input then dry/wet selects, disabled holds latch. Original exchange8 states/74680 comparisons, route96/288, PCM27, all zero error (accelerator outputs supplied, divide abstracted). C source/test not compiled. Separate chronological IR8192 oracle NOT proven original alignment. FIRA target and alternate routes remain open; no production changes or detailed budget recalculation.
