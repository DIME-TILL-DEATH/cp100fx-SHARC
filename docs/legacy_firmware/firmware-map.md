# Legacy MONO firmware — coarse functional map

> Historical MONO firmware research, not a current implementation guide. Old research source paths, scripts, build commands and test results below describe the original investigation only; those files are not retained in dev. Maintained code and runnable tests: [effect-library](../../sharc-cces/effect-library/README.md). Current decisions: [library-decisions.md](library-decisions.md). Numerical estimates are not target measurements.

2026-12-25, LDR blob 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6. See [binary-analysis](binary-analysis.md), [feedback and LEDs](feedback-and-leds.md), [protocol](protocol-and-modules.md). Addresses are SW (16-bit short-word program memory) unless DM/NW or ISA explicitly stated. Regions below are **analysis windows, not recovered linker sections or proven function boundaries**. Labels are working labels, not original symbols.

Method: reparse all INIT_L16 records (39930 initialized words), scan for 48-bit direct DM accesses with first parcel 0x10xx (read) or 0x11xx (write), following two parcels high/low address, and for CJUMP sequences 1804 0012 xxxx. Match against adjacent instructions, reset flow, ISR registrations and known STM32/schematic behavior. Since scan slides over every short word, false instruction boundaries are possible; anchor decoded examples are manually checked against [Ghidra ISA/VISA definitions](https://github.com/roblg/ghidra-sharc/blob/main/data/languages/sharc214xx.sinc). Indirect accesses, relative calls and jump tables are not exhaustively enumerated. No full Ghidra run or target test.

## Major windows

| SW range / entry | Working label | Evidence / confidence |
|---|---|---|
| ISA 8C000–8C0FF | reset and vector table | Recovered from FINAL_INIT |
| 124300–1244AD | early/runtime support | Unclassified |
| 1244AE–124B33 | ISR dispatch/context wrappers | Vector targets at 0x29 SW intervals, table DM B200C, common return |
| 124B34–124DBF | shared numerical/runtime helpers | Repeated calls to 124B34, 124BAB, 124BC1, 124D43, 124D73; function semantics open |
| 124DC0–12545A | startup and shared utilities | Reset calls 124DC0; helpers 124EC3, 124F93, 12501D, 1253F6, 12542A |
| 12545B–12549E | reset/C runtime handover | Calls 12DE32, delayed branch to 125C6A from 12548A |
| 12549F–1254B9 | timer/LED ISR | Registered handler, TM1STAT/SRU_PIN3 candidate mapping, exact IOP accesses; see LED notes |
| 1254BA–1259BB | shared DSP/utility routines | Float math and state globals; individual roles unknown |
| 1259BC–125C69 | SPI command receiver/dispatch region | RXSPI read at 1259C5, SDRAM state/dispatch and READY writes; upper boundary approximate |
| 125C6A–125EF5 | application startup, initial data loading, main service loop | Reset branch, initialization calls, SPI polling, ISR registration and repeat loop |
| 125EF6–125FCF | DSP helper routines | Calls from startup / big ISR to 125EF6, 125F18, 125F46, 125F74, 125FA2; use of DM C0050/C0054 groups |
| 125FD0–126ABF | large audio ISR candidate | registered P3I, substantial floating-point arithmetic, hardware loops, many helper calls, IOP/LED tail; return-like sequence at 126A2D–126A4C, branches after it reach earlier code. Exact CFG/ISR extent unresolved |
| 126AC0–129F53 | DSP computation/initialization/helper pool | Called from audio ISR and startup; effect identities and coefficient math unknown |
| 129F54–129FDA | PLL/external memory init candidates | PMCTL 2000 and 1800..1807 register references; called during startup |
| 129FDB–12AA5D | DSP helper/algorithm pool | Cross-references from audio and command processing; modules not yet assigned |
| 12AA5E–12D0F9 | foreground update/algorithm and coefficient candidates | Main-loop call into 12AA5E, internal backward branch; calls into earlier DSP routines; do not call whole region coefficient-only |
| 12D0FA–12D47D | SRU and DAI setup cluster | dense direct references 2430..247B; entry 12D0FA, call to 12D27D from startup |
| 12D47E–12D5DD | SPORT/DMA, DPI/SPI, timer and digital I/O setup | register clusters 0800..0C4F, 1000..1084, 1408..140C, 1C00..1C22, 2490..24A0 |
| 12D5DE–12D97E | remaining peripheral/runtime helpers | Timer width references 12D644/12D65C; calls to 12D5F7 from ISR, 12D91D from startup |
| 12D97F–12DF20 | runtime IRQ registration/service and default handler | table xref 12DB9B, registration 12DE7E, startup call 12DE32, default 12DF03 |

## Startup and foreground

Reset SW 12545B calls 124DC0 and 12DE32, then 12548A sequence 063e 0412 5c6a (delayed branch to 125C6A). From 125C6A direct calls to 129F92, 129F54, 12D91D, 126C1A, 126D4F, 126E34, 12D27D and other helpers. 125E07/125E3A/125E6F read DM 1002, BCLR bit 5, write DM 1002 at 125E0D/125E40/125E75, read DM 1004 at 125E10/125E43/125E78. Preceded by polling loops and DAI READY manipulation at 2461. These are startup receive paths; match exact data-transfer order against STM32 preset loader.

After two ISR registrations at 125EAC and 125EC1, foreground loop:

- 125DF6: 0f95 1002, I5 = 0x1002 (signed 16-bit immediate).
- At 125ED2 area: 9b52, R2 = DM(I5,M5) (postmodify); ABI M5=0, then 023e 0033 0502 = BTST R2 BY 5. Conditional back-branch near 125ED6; 9b72 = DM(I5,M5) = R2 after bit clear. Need verify precise instruction starts and all changes to I5/M5 along path.
- 125EDF: CJUMP (1259BC) (DB), whose 1259C5 instruction 100c 0000 1004 reads R12 = DM(0x1004).
- 125EEC: CJUMP (12AA5E) (DB) after write to DM B78F1, followed by backward branch. Candidate for foreground state updates.
- 1259BC vicinity references external DM 660008, 660006/7, 77262C, 76602C, B78D9/B78F0 and masks E000/1000/2000/F000. Need reconstruct framing and dispatch table; do not identify wire encodings solely from those constants.

Conclusion: strong binary evidence for foreground SPI polling; not merely absence of SPI IRQ registration. Exact command routing/parameter writes and all concurrency paths open. HRM identifies SPISTAT bit 5 RXS; direct polling is established. Exact W1C and active IRQ mask/PICR still need verification.

## Audio ISR and helper anchors

Registered large handler SW 125FD0. Example CJUMP sites/targets (non-exhaustive): 12615D→126E83, 126317→127CEE, 126384/1263DF/12643E/126458/1264EB/126516→12542A, 1264D0→125F74, 1264D7→125FA2, 1264FB→125F18, 126502→125F46, 126713/1267BC/1267D6/1267EF/12683C/1268BE→1253F6, 12673B→12D5F7, 12679A/1268A1→128234, 1267A4/1268AD→129FDB, 1268CD→126D79, 1268DC→129B22. These are likely computational/support functions; no one-to-one assignment to effects yet. Many operations are inline; call order alone cannot establish DSP chain. Trace dataflow from input buffer through stage taps (IND_SRC) and output buffer.

DM 0x5000 writes at 126090/126095 and 127C56; 127C3D–127C56 also uses 2001/501C. Candidate hardware acceleration block, register definitions not yet verified. Do not label it FIR/IIR or claim utilization without exact register mapping.

## Search priorities

1. Recover actual control-flow graph of 125C6A, 1259BC, 125FD0 and 12AA5E. Identify dispatch for module IDs 4, 14, 15, 32 and parameter writes.
2. Recover audio buffers and SRU/PICR/SPORT/PCG initialization, identify main audio sample/block size, sideband I2S stream and channel selection.
3. Identify LED timer and signal envelope, blink, PWM/fade, status and TAP controls; map references by LED pin fields.
4. Use selector ID 15 tap locations plus module-specific parameters to name the DSP stage blocks. Prove real order incl. EQ/PH/FL pre/post and Tremolo relative to DL/ER/RV.
5. Extract coefficient conversion functions and state layout, then reconstruct module reference code. No recovered algorithms are claimed yet.

## Stage 1 refinement

[Audio-link evidence](audio-link-and-usb.md): 129F92 PLL, 12D2AD–12D2EA PCG, 12D27D setup, 12D385–12D45E SRU routes, 12D4DB–12D530 five DMA chains, 12D539/12D53F/12D545 SPORT controls. DM E49A8–E49C7 TCBs, B78E6–B78EB audio buffer pointers, E4BD0 returned MCU data. 126B5A/126B6E/126B7B PCG runtime changes remain open. See [current plan](reconstruction-plan.md).

## Follow-up — stronger anchors

1259BC runtime SPI32 receive; external DM 660008..660028 = 33 command case pointers; 125B44→126B52 tuner clock control; 125B4E→B7B03 indicator selector; 125ECB foreground checks B78F1 (audio-side writer 1264B6), 125ED3 polls SPISTAT directly; 12DE7E registration → 12D97F generic mask setter. P3I/125FD0 audio and P10I/12549F timer/LED are strongly supported by default routing and masks, no exhaustive indirect PICR/mask proof. [Detailed SPI/IRQ](spi-and-interrupts.md), [command dispatch](command-dispatch.md).

## Stage 3 LED and modulation anchors

[LED reconstruction](led-reconstruction.md): 1260A1..126103 TAP countdown, 126104..126152 input peak, 1268E9..126941 input LED branches, 1269A9..126A9F output peak/LED and timer trigger; 127D4F Chorus, 128277 Flanger, 12A024 Phaser, 12D61C Tremolo source checks and phase-dependent TM1W writes. Phase variables BBEAE/BCEDC/E48D0/E4BE9; Tremolo audio call 12673B→12D5F7. These are evidence for module computation, not full stage boundaries.

## Stage 4 parameter anchors

[Tremolo](tremolo-reconstruction.md): 12D80E..12D91C setter, DM E4BE2..E4BE8 table; 12D5F7..12D80D phase, waveform and gain target/smoothing; 126693..1266C4 actual two-channel gain multiply via E4BDF/E4BE0; B7E06/07 producer paths and real processing order still open. Math helper anchors 124BC1 power, 12501D square root candidate, 124300/124303 division. Delay 127338 table DM 77263D..77264A; 12758B/12759D time writes, 772631=24*time_ms. See command-dispatch.

## Stage 4 milestone B: half-rate effects and nested tables

12AA5E foreground audio processing: 12AA64→1270AB Delay, 12AABE→12790D ER, 12AAA0→12ACB7 Reverb candidate, shared D7EA..D7F5. B78E5 modulo2 toggler and parity0 publication B78F1; nominal 24k time-domain path, 48k ISR mix. Delay SDRAM 77264C..78264B 65536 words. Phaser 129FDB and Flanger 128234 each called from two selector-gated slots. Tremolo output gain126693/1266BE follows common wet/dry path; stage order strong ordinary-route evidence, alternate modes open. [Dataflow](audio-dataflow.md), [Delay](delay-reconstruction.md), [nested table map](parameter-case-map.md).

## Stage 4C additional anchors

[Remaining controls](remaining-controls.md): common modulation mix, EQ signed F/Q states BD738..742, Reverb scalar/helper states 80A400..404, Gate126DDD, Compressor126C74 nested B7E15, RF129DD1. [Amp banks](amp-type-tables.md): DM B20D0..B78CF 22*1024 floats; ID23 cases copy to E44D0, Flat B78D6. Full filter-helper and accelerator CFG still open.

## Stage4D source-assisted anchors

[Ultima cross-reference](ultima-cross-reference.md): first-order HPF/LPF pairs128ED7/128F01 and128F2B/128F55; Gate state126E83 B7E4A/B7E4C/B7E51; compressor ratio126CE2/attack126D0D/release126D31, consumer126D79. ER actual30-word table B7E58 and loop37 (1279B6); exact Hall/Room/Plate/Gate-Reverse tables BD6F6..BD72D and E48F8..E49A7. Candidate RV runtime targets1286BC,12C133,12A462,12CB10,12B731; type0 separate. Amp nonlinear clip anchors1261D8/126592, output clip126674..6E5; full CFG remains to transcribe.

## Stage 4E helper anchors

12906A peaking coefficient helper BD7C6..CB, writes B2/B1/B0/-A2/-A1; 128F7F high shelf; 129671 low shelf120Hz; Preamp12994D..129B21 six tone sections. Compressor126D79 uses initialized epsilon B7E0B/0C, slope B7E0D, threshold B7E24, output B7E2D; makeup126C95..CD5. Static clip in ISR1261D8..203 /126724..73A and output126693..1266E4. [Evidence](biquad-dynamics-reconstruction.md).

## Stages5/6A FIR and transport anchors

[FIR/IR](fir-ir-reconstruction.md): DM E0000/E000E/E001C 13-word FIR descriptors, runtime chain setup127C2A..127C59 and restart126090..126098. Batch126051..126086 transfers 24 amp and cabinet samples and sums primary/aux outputs. Amp B7E02 -> B7B40, cabinet B7E03 -> B7B28; returns B7DF4/B7DF3 used126207/126233. Active IR E1070/E30A0, amp E44D0; preset IR backing6A002C, parameter backing76602C, 99*8192 and99*512 words. Boot125DF6..125E95, runtime1259C8..125AA0, signed PCM >>8 *1.19e-7f. Exact stream validation and all alternate routes remain open.

## Stage7A sample cores

FL128234..1283BC, ring BCEE8..BD6E7, cursor BD6EA, previous wet BD6E9, waveform table66002A. PH129FDB..12A154, E48D5 loop count, fixed E48F0 + loop E48E4, E48DF feedback, E48E1 coefficient. ER12764F..1278DF core, B7E7E..BBE7D ring, cursor BBE7E, outputs BBE81/82, wet/ramp BBE84/85. [Evidence, interpreter and host reference](modulation-er-reconstruction.md).

## Stage7B time-effects anchors

[Reverb](reverb-reconstruction.md): setup dispatch12B42B, runtime12B4B3, Default12AD27, Hall1286BC, Room12C133, Plate12A462, Spring12CB10, Gate/Reverse12B731; mode tables DM80A405..80A410, ring80A412..83A411, cursor83A478; predelay ring78268A..786689. [Delay core](delay-core-reconstruction.md): 1270AB..127337; reverse1271D7..127248, HPF/LPF feedback127255..1272B4, D2/pan/write1272B5..127337. Static anchors, not complete verified function semantics.

## Stage7D Reverb verified windows

Original layout windows1284B8..1286AD (Hall),12BF50..12C122 (Room),12A290..12A451 (Plate),12B523..12B71E (Gate/Reverse); exact96-word comparison DM83A418..83A477. Spring Time12CAA7..12CB07, BD7F6..FC. Core windows1286BC..128E56,12C133..12CA62,12A462..12AA2F,12CB10..12D0D5,12B731..12BF2F (end exclusive). F4 input, phase83A412, cursor83A478, A/B C00C8/C00C9. Actual modulo196608 in restricted interpreter. [Evidence/tests](reverb-reconstruction.md). Default and wrapper open.

## Stage7F Default

Core12AD26..12AF03, alternate branches12B103/12B08A, DM78266F selector; 16 comb lines78668C..7F6D2B stride0x706A, 8 diffusion7F6D2C..80A2DB stride0x26B6; short input delay80A2F6..80A3F5; C00CC..DB gains, DC..EB histories, FC..10B comb lengths,10C..113 diffusion lengths,114..123 and124..12B indices. C00C8/C9 outputs. Coefficient setup12ABA6/12AAEC/12AC88/12AB60 still open. [Evidence/tests](reverb-default-reconstruction.md).
