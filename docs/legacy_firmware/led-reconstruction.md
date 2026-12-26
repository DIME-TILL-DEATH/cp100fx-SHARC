# Legacy MONO LED control — stage 3

> Historical MONO firmware research, not a current implementation guide. Old research source paths, scripts, build commands and test results below describe the original investigation only; those files are not retained in dev. Maintained code and runnable tests: [effect-library](../../sharc-cces/effect-library/README.md). Current decisions: [library-decisions.md](library-decisions.md). Numerical estimates are not target measurements.

2026-12-25. Original LDR Git blob 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6. SW = short-word program address, DM = normal-word data address. BINARY: targeted decoding of initialized VISA parcels, constants and cross-references; not full CFG, simulator or target test. STM32 and schematic anchors in [feedback-and-leds](feedback-and-leds.md) and [mono-hardware](mono-hardware.md). Decoder reference [SHARC ISA/VISA SLEIGH](https://github.com/roblg/ghidra-sharc/blob/main/data/languages/sharc214xx.sinc); [ADSP-214xx HRM](https://www.analog.com/media/en/dsp-documentation/processor-manuals/adsp-214xx_hwr_rev1.1.pdf), chapter 16, especially 16-7..16-11 (timer single-width mode); [HTML mirror](https://www.manualzz.com/doc/70715462/analog-devices-sharc-adsp-2148-series-hardware-reference-...). No change to production source.

## 1. GUI selector and effect phase state

MCU menus set LED_INDICATOR with source 4 FL, 5 CH, 6 TR, 7 PH. SPI command 15 writes selector DM B7B03 at SW 125B54. Full initialized SW scan finds eight read references (1260BA, 1260C1, 1266EA, 126A0D, 127D4F, 128277, 12A024, 12D61C). The following four local branches directly match MCU mode values and each writes TM1W.

| Effect | Selector | Read/condition SW | Phase-like state DM | Width writes SW | Control setter SW |
|---|---:|---|---|---|---|
| Flanger | 4 | 128277; 12827D BTGL bit2, zero test | BCEDC | 1282AD / 1282BE | 1283BD |
| Chorus | 5 | 127D4F; 127D54 compare 5 | BBEAE | 127D80 / 127D91 | 12813C |
| Tremolo | 6 | 12D61C; 12D621 compare 6 | E4BE9 | 12D644 / 12D65C | 12D80E |
| Phaser | 7 | 12A024; 12A029 compare 7 | E48D0 | 12A055 / 12A066 | 12A17F |

The selector guards LED width calculations, not necessarily execution of the effect itself. These are effect-side phase/LFO anchors, not proven complete processing function boundaries or chain order. Tremolo 12D5F7 is called from audio ISR at 12673B; 12D60A reads E4BE9 and 12D60D E4BDC (initial float 1e-5), 12D610 adds phase and step, nearby code wraps with 1.0; further waveform/envelope state follows width calculation. E4BDC writes 12D887 and 12D907 in Tremolo setter region. Useful starting point for reconstructing rate and waveform parameters at stage 4/7.

## 2. Recovered pulse-width transfer function

All four phase-dependent paths compare phase to 0.5, square either phase or its reflection 1-phase, multiply by float constant raw 4A7FFFE0 = 4194296.0 and convert to unsigned integer for TM1W. Example Tremolo:

```
12D62B 1002 000e 4be9   R2 = DM(E4BE9)
12D62E 0f01 3f00 0000   F1 = 0.5
12D631 cb21             COMP(F2,F1)
12D632 0722 0400 001c   conditional branch (GE), delayed
12D635 0f01 4a7f ffe0   F1 = 4194296.0
12D638 0f00 4f00 0000   F0 = 2^31 (unsigned-conversion support)
12D63B cf22             F2 = F2 * F2
12D63C cf21             F2 = F2 * F1
...                     unsigned float-to-int conversion sequence
12D644 1102 0000 140c   TM1W = R2
...
12D64F 0f0c 3f80 0000   F12 = 1.0
12D652 0188 22c2        F2 = F12 - F2
12D654 cf22             F2 = F2 * F2
12D655 cf21             F2 = F2 * F1
...
12D65C 1102 0000 140c   TM1W = R2
```

Equivalent pseudocode for valid normalized phase x in [0,1] (not original C, not a replacement for target rounding/zero-width edge handling):

```c
float v = (x < 0.5f) ? x : (1.0f - x);
uint32_t width = (uint32_t)((v * v) * 4194296.0f);
```

The phase-folded quadratic curve yields width 0 at endpoints, about 262143 at x=.25/.75, 1048574 at .5. The midpoint is one count below TM1PRD=0xFFFFF=1048575, strongly suggesting intentional range selection. The repeated 2^31 conversion pattern is compiler support, not a modulation coefficient. Need verify exact TRUNC and conditional conversion and valid x range (zero-width timer boundary); no claim original source or calibrated perceptual gamma. The quadratic response gives smooth variation in LED duty as LFO phase changes, separate from audio modulation waveform type. Do not equate LED phase shape with actual DSP LFO waveform.

## 3. Timer1 pulse start and end

Register setup:
- 12D59E/12D5A2 clear TM1CTL/TMSTAT; 12D5A9 writes M6=1 to TM1CTL; 12D5AC writes TM1PRD=0xFFFFF; 12D5B0 arithmetic shift -1; 12D5B5 writes initial width=0x7FFFF; 12D5BE writes TM1CTL|0x14 (result 0x15). PWM_OUT mode 01, pulse high bit2, IRQEN bit4, PRDCNT clear = single-width pulse, not continuous hardware PWM.
- 1269F3..126A09 reads B78D0, compares unsigned count to 600 (1269F8..FA), increments/stores in delayed branch slots 1269FE/1269FF, resets at 126A07 when limit reached. B78D1 checked 126A02; set at 126945 (branch from selector group). Exact startup/reset/gating and off-by-one cadence still open. Roughly 600 audio ISR calls per PWM trigger (~12.5 ms, ~80 Hz assuming one call/frame at 48 kHz).
- 126A1B..126A23 sets SRU_PIN3 field for DAI P14 to HIGH; 126A24..126A2C BSET bit10 in TMSTAT (Timer1 enable).
- P10I at 12549F sets bit1 in TMSTAT (Timer1 IRQ latch W1C), masks P14 field and sets LOW (1254A8..1254B5). This establishes software-controlled high/low edge on DAI, timed by one-shot peripheral timer. No continuous PWM output routing to DAI required.
- HRM states each width count corresponds to two PCLK cycles. At previously calculated PCLK=221.184 MHz, full-scale width gives ~9.48 ms high, x=.25/.75 ~2.37 ms, approximate maximum high fraction ~76% of 12.5 ms trigger interval. These are derived values, not measurements. Minimum/zero widths and exact retrigger handling not proven.

## 4. TAP blinking and tuner

Separate countdown B7B02 read 1260A1, decrement C622 at 1260B9, reload from 772631 at 1260BD and double C022, store 1260CA. Initial DM 772631=40000 (0x9C40). 1260C4 tests selector group by right shift two; 1260CD..1260D3 tests upper selector 7, branches to 126942/126945; 1260D4 compares PCG divisor 18. 1260E2..1260ED drives P14 LOW, 1260EE..126103 compares countdown to (772631 >> 3) and conditionally drives HIGH. Thus TAP timing uses audio-sample countdown rather than Timer1 width calculation; exact state branches and period multiplier need CFG verification. Do not assume observed tap period equals raw stored delay samples.

772631 written 127593 (shift left eight of argument) and 1275B1 in Delay setter vicinity, strong link to delay time/tempo. Trace actual parameter indices, units and global tempo ID32 (DM 660005) in stage 4. No need to resolve full delay algorithm solely for LED. TUNER_PROCESS ID14 path 126B52 selects 216 and explicitly sets P14 LOW at 126B65; clock divisor 18 comparison in audio handler gates normal LED operation. MCU PB11 TAP_GREEN handled separately for tuning center. Tuner clock switch recovered previous stage.

## 5. Signal-level LEDs: separate peak detector

Input candidate raw sample DM B7E04 converted at 126104..12610A with FLOAT BY -31, abs at 12610E..126110; compare with previous B7B04 and update at 12611A if new peak is greater. Output-side candidate B7B0F abs at 1269A9..1269AD and max against B7B06 at 1269AE..1269B7. These are peak accumulators, not PWM width variables. Counter B7B05 compared to 0x7D0=2000 at 126122 and 1269BB; increment and reset in output branch. Approx 41.7 ms peak window at 48k per-frame ISR, exact cadence conditional. Peak variables cleared after threshold display. Constants 3F4CCCCD=0.8, 3ECCCCCD=0.4, 3A03126F=0.0005. The last constant is a **comparison threshold**, not a decay decrement; earlier decay hypothesis superseded. No continuous signal LED fade envelope proven.

| Normalized peak | Low threshold branch | Expected logical green/red |
|---|---|---|
| <=0.0005 | quiet | LOW / LOW |
| >0.0005 and <=0.4 | signal | HIGH / LOW |
| >0.4 and <0.8 | intermediate | HIGH / HIGH |
| >=0.8 | high | LOW / HIGH |

Boundary and GPIO states derived from COMP + conditional branches and SRU masks, subject to complete CFG cross-check. Physical color/polarity should be verified on actual front-panel wiring. No assertion these are actual clipping levels, since full scaling and input/output tap source not completely mapped.

Input LED1G P04 (PIN0 bits21..27) / LED1R P18 (PIN4 bits7..13): threshold branches 12612C, 126135, 1268F9; writes 126141/12614B, 1268F0, 126907/12691A, 126929/126937. Output LED2G P17 (PIN4 bits0..6) / LED2R P16 (PIN3 bits21..27): thresholds 1269C9, 1269D6, 126A5F; writes 1269E4/1269EB, 126A56/126A69/126A7B, 126A8A/126A96. Both peak reset branches support windowed indication. LED3R P14 is TAP/phase PWM; LED3G is MCU PB11. MCU LED4G/LED4R ownership per schematic, not reconstructed here.

## 6. Status and next work

Stage 3 substantially recovered: explicit selector, four phase states and quadratic duty law, single-width Timer1/software pulse edges, separate sample countdown TAP path and peak level windows. Open (nonblocking): actual timing/LED polarity measured on board, exact timer zero-width handling and gating, detailed global tempo/time mapping, exact signal source and scaling, complete LFO waveform/state. Preserve these for effect reconstruction. Proceed to stage 4 command parameter dispatch and coefficient conversion (especially module IDs 8/10/32 and 4). No production modifications, new executable legacy source or target testing. The pseudocode is evidence documentation; do not integrate as a recovered full module yet.

## Stage 4 follow-up: TAP timing

Delay parameter table DM 77263D..77264A recovered. Position11 high-byte setter 12758B and position12 low-byte setter 12759D reconstruct time_ms and multiply by 24 before storing 772631 (1275AE..1275B1). Audio ISR doubles for countdown reload (48*time_ms samples) and compares countdown for equality to 772631>>3 before setting P14 HIGH. Consistent with TAP period in milliseconds and approximately 1/16-period pulse in ordinary 48k mode, exact gating/off-by-one and physical polarity open. [Dispatch evidence](command-dispatch.md). Tremolo rate/TAP and LFO coefficient formulas in [Tremolo reconstruction](tremolo-reconstruction.md).
