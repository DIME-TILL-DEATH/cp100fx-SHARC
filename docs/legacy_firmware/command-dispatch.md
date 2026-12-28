# Legacy MONO command dispatch — recovered entry map

> Historical MONO firmware research, not a current implementation guide. Old research source paths, scripts, build commands and test results below describe the original investigation only; those files are not retained in dev. Maintained code and runnable tests: [effect-library](../../sharc-cces/effect-library/README.md). Current decisions: [library-decisions.md](library-decisions.md). Numerical estimates are not target measurements.

2026-12-25. LDR blob 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6. Names from STM32 enum; entries from binary, not recovered original symbols.

Scan all INIT_L32 records including external memory, not just internal SRAM. DM 0x660008 contains 33 SW code pointers indexed by module ID 0..32. Receive routine SW 1259BC reads RXSPI at 1259C5; extracts low 16-bit command and upper 16-bit argument and uses the table. Framing and IRQ evidence: [spi-and-interrupts.md](spi-and-interrupts.md). Argument low byte parameter, high byte value. Startup/streaming payload state machines, all parameter bounds and semantic interpretation of shared/default entries remain to be recovered.

| ID decimal | STM32 module name | DM table slot | SW case entry / direct call target if identified |
|---:|---|---|---|
| 0 | PRESET_FULL | 660008 | 125A3B |
| 1 | PRESET_VOLUME | 660009 | 125AA5 |
| 2 | CAB_DATA_PRIMARY | 66000A | 125ACC |
| 3 | CAB | 66000B | 125AE0 → 126BA9 |
| 4 | MODULES_ENABLE | 66000C | 125AEA → 1254BA |
| 5 | CHORUS | 66000D | 125AF4 → 12813C |
| 6 | PHASER | 66000E | 125AFE → 12A17F |
| 7 | REVERB | 66000F | 125B08 → 12B18F |
| 8 | DELAY | 660010 | 125B12 → 127338 |
| 9 | EQ | 660011 | 125B1C → 129581 |
| 10 | TREMOLO | 660012 | 125B26 → 12D80E |
| 11 | AMP | 660013 | 125B30 → 126ABF |
| 12 | PROGRAMM_CHANGE | 660014 | 125A3B |
| 13 | FLANGER | 660015 | 125B3A → 1283BD |
| 14 | TUNER_PROCESS | 660016 | 125B44 → 126B52 |
| 15 | IND_SRC | 660017 | 125B4E |
| 16 | CAB_DRY_MUTE | 660018 | 125B58 |
| 17 | EARLY_REFLECTIONS | 660019 | 125B87 → 12797E |
| 18 | CAB_DATA_SECONDARY | 66001A | 125A3B |
| 19 | MASTER | 66001B | 125B91 |
| 20 | unused in MCU enum | 66001C | 125A3B |
| 21 | MASTER_VOLUME_CONTROL | 66001D | 125BBE |
| 22 | EQ_BAND | 66001E | 125BEB → 129767 |
| 23 | AMP_TYPE | 66001F | 125BF5 → 127A13 |
| 24 | DSP_RUN | 660020 | 125BFF |
| 25 | SPDIF | 660021 | 125C08 |
| 26 | PREAMP | 660022 | 125C2C → 129905 |
| 27 | CAB_CONFIG | 660023 | 125C36 |
| 28 | GATE | 660024 | 125C3C → 126F3F |
| 29 | COMPRESSOR | 660025 | 125C46 → 126FA1 |
| 30 | RESONANCE_FILTER | 660026 | 125C50 → 129DD1 |
| 31 | MUTE | 660027 | 125C5A → 125510 |
| 32 | GLOBAL_TEMPO | 660028 | 125C64 |

Shared 125A3B entries are not proof that boot/streamed PRESET_FULL, PROGRAMM_CHANGE or CAB_DATA_SECONDARY are unsupported; only this dispatch table is mapped. MCU ID33 INPUT_CONFIG is outside the recovered MONO table. Do not use setter order as DSP chain order; callees are parameter/control anchors, not established sample-processing functions.

## Two verified semantics

- ID 14 TUNER_PROCESS: case 125B44 calls 126B52. MCU tuner enable uses parameter 0 (and mutes codec), disable parameter 1 (and unmutes). Branches in 126B52 select PCG divisor 216 or 18. Writes to E49C8 and PCG_CTLA1 (24C1); see [audio-link-and-usb](audio-link-and-usb.md). Also DAI PIN3 RMW and call 12AACE on restoration path; purpose of latter not yet proven.
- ID 15 IND_SRC: 125B4E `023e 1010 0024` extracts low 8 bits of R4 (argument parameter); 125B51 delayed jump `073e 04ff feea` with 125B54 `1102 000b 7b03` writes R2 to DM B7B03. This ties MCU indicator selector to a concrete DSP variable. Trace audio/LED reads next. Source enum see [feedback-and-leds](feedback-and-leds.md).

This is a stage-4 head start, not complete module parameter reconstruction. Reproducible extraction: parse little-endian LDR headers from offset 0x600 as in binary-analysis.md; collect all tag4 DM words; enumerate address 0x660008+i for i=0..32 and verify each target in initialized SW tag3 records.

## Stage 3 semantic anchors

[LED reconstruction](led-reconstruction.md) maps four selectors to phase variables and code: FL BCEDC/128277, CH BBEAE/127D4F, TR E4BE9/12D61C, PH E48D0/12A024. Tremolo phase step E4BDC (writes 12D887/12D907); delay timing 772631 (writes 127593/1275B1). These provide concrete targets to link parameter cases and audio processing next.

## Stage 4: nested parameter tables and Delay TAP

[Tremolo reconstruction](tremolo-reconstruction.md) recovers ID10 seven case entries, parameter laws and audio gain anchors; enable ID4 array base B7902, index9 B790B read by Tremolo. Delay ID8 entry 127338 loads DM 77263D as parameter table and checks index against 14 (12733E). Full DM 77263D..77264A pointers match [MCU Delay positions](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/accessors/delay_setters.h):

| Position | Parameter | SW case |
|---:|---|---|
| 0 | Mix | 12735A |
| 1 | Feedback | 12739C |
| 2 | LPF | 1273AD |
| 3 | HPF | 1273F9 |
| 4 | Pan1 | 127440 |
| 5 | Volume2 | 127485 |
| 6 | Pan2 | 127496 |
| 7 | Offset | 1274DB |
| 8 | Modulation | 12751A |
| 9 | Modulation rate | 12754A |
| 10 | Direction | 12757F |
| 11 | Time high byte (LO name) | 12758B |
| 12 | Time low byte (HI name) | 12759D |
| 13 | Tail | 12760C |

ID8 pos11: 12758D `023e 0000 0821` R2=R1<<8; 127593 store DM 772631. Pos12 12759D loads upper partial word; 1275A0 `4dfe 0e04 1121` adds R2+R1 (low byte) into R1, 1275AE loads 24, 1275B0 `c71c` R1=R1*R12 (SSI), 1275B1 stores 772631. Thus after complete update, 772631=24*time_ms. LED countdown reload doubles it (1260BD/1260C0), nominal period 48*time_ms samples = time_ms at 48k. 1260F4 shifts 772631 right 3 and 1260F7 compares count, 1260FA conditional NE branch skips HIGH write; HIGH set on equality, consistent with approximately 1/16-period LED pulse (exact off-by-one/gating open). See [LED reconstruction](led-reconstruction.md). Timing is computed, not measured. Further delay coefficients, actual buffer length/interpolation, global tempo ID32 and tail behavior not decoded. Do not infer stage order from table positions.

## Stage 4 milestone B

[Delay parameter laws](delay-reconstruction.md) now link all 14 cases to state, including half-rate memory and global tempo packed flag. [Nested tables](parameter-case-map.md) records 13 tables / 134 bounded entries, including 23 amp-type choices. Pre/post state: B7997 Phaser, B7998 Flanger, B78DA EQ. [Audio dataflow](audio-dataflow.md) gives foreground Delay/ER/Reverb and late Tremolo anchors. Full semantics and complete CFG remain open.

## Stage 4C

See [remaining module controls](remaining-controls.md) for all remaining audio module families, and [Power Amp banks](amp-type-tables.md) for 23 types. Main controls ID19/21 and candidate ID1 use normalized square; mono CAB ID3 positions1..5 are return paths. Exact shared helper and preset/streaming state machine remain open.

## Stages5/6A IR transport refinement

[FIR/IR reconstruction](fir-ir-reconstruction.md) maps boot 8192 IR +512 parameter words per preset, backing bases6A002C/76602C and active banks E1070/E30A0. Runtime ID2 stream flag/counter660006/7 and thresholds1000/2000/21FF, same PCM scale33FF8CF1. The ordinary MONO upload has contiguous primary/aux IR halves; alternate-mode ID18 and complete header/bounds verification remain open.
