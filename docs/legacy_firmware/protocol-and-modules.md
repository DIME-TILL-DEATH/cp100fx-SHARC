# STM32 → legacy SHARC: параметры и цепочка модулей

> Historical MONO firmware research, not a current implementation guide. Old research source paths, scripts, build commands and test results below describe the original investigation only; those files are not retained in dev. Maintained code and runnable tests: [effect-library](../../sharc-cces/effect-library/README.md). Current decisions: [library-decisions.md](library-decisions.md). Numerical estimates are not target measurements.

## Источники и назначение

Владелец предлагает использовать STM32 как семантическую карту бинарного DSP: STM32 загружает пресеты, IR и отправляет значения параметров SPI. Найдя receive/dispatch/storage в SHARC, восстановить пересчёт управляющих значений в коэффициенты и фактическую последовательность обработки.

STM32 dev, [module_parameter.h](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/module_parameter.h), [preset.h](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/preset.h), [modules.h](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/modules.h), [accessors](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/tree/dev/src/application/accessors), [sharc.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/periphery/sharc.cc) (blob 0a97d3263bfaea7e41fd6fc53e922797cbc76555), [sharc_task.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/tasks/sharc_task.cc), [existing SPI documentation](../sharc-dsp.md). Текущий MCU source может содержать расширения, которых нет в данном LDR; факт отправки не доказывает поддержку DSP.

## Подтверждённое MCU framing

MONO выбирает Pangaea_CP100FX_1.ldr если cab_type != CAB_CONFIG_STEREO; иначе Pangaea_CP100FX_1_duble_fir.ldr. Stereo uses separate image. Boot SPI2 slave 8-bit LSB-first; runtime master 16-bit MSB-first, CPOL high/CPHA second edge. READY: PB9 falling edge, MCU polls EXTI pending and clears it. DSP_SendParameter waits READY, CS low, sends first word parameter | (value << 8), then module, waits TXE/BSY, CS high. Startup presets 0..98: number twice, primary/secondary IR or aux, 512 bytes modulesBuf, finish marker 100 twice. IR 4096 samples × 3 bytes, packed to 32-bit then sent high halfword and low halfword. Runtime preset/IR data commands are distinct from startup. See sharc.cc for exact paths and ordering.

HYPOTHESIS (OWNER): runtime SPI receive/parser may run in main loop; not yet established. Trace SPI registers/status, READY pin, CS, RX words and storage; distinguish startup mode, runtime polling, interrupt/DMA and possible work deferred from ISR. Follow preset index and activation, including safe simultaneous audio read. Determine actual DSP byte offsets and conversions from binary.

## Module IDs from STM32 enum (decimal)

| ID | Name | ID | Name |
|---:|---|---:|---|
| 0 | PRESET_FULL | 1 | PRESET_VOLUME |
| 2 | CAB_DATA_PRIMARY | 3 | CAB |
| 4 | MODULES_ENABLE | 5 | CHORUS |
| 6 | PHASER | 7 | REVERB |
| 8 | DELAY | 9 | EQ |
| 10 | TREMOLO | 11 | AMP |
| 12 | PROGRAMM_CHANGE | 13 | FLANGER |
| 14 | TUNER_PROCESS | 15 | IND_SRC |
| 16 | CAB_DRY_MUTE | 17 | EARLY_REFLECTIONS |
| 18 | CAB_DATA_SECONDARY | 19 | MASTER |
| 20 | unused in enum | 21 | MASTER_VOLUME_CONTROL |
| 22 | EQ_BAND | 23 | AMP_TYPE |
| 24 | DSP_RUN | 25 | SPDIF |
| 26 | PREAMP | 27 | CAB_CONFIG |
| 28 | GATE | 29 | COMPRESSOR |
| 30 | RESONANCE_FILTER | 31 | MUTE |
| 32 | GLOBAL_TEMPO | 33 | INPUT_CONFIG (STEREO only) |
| 255 | DSP_NOT_USED | | |

Enable indices from modules.h: AMP=0, CAB=1, EQ=2, DELAY=3, PHASER=4, FLANGER=5, CHORUS=6, EARLY_REFLECTIONS=7, REVERB=8, TREMOLO=9, PREAMP=10, GATE=11, COMPRESSOR=12, RESONANCE_FILTER=13, MASTER_EQ=14. Not chain order.

## GUI order and pre/post

[ModulesMenu::arrangeModules()](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/gui/menus/modulesmenu/modulesmenu.cc), blob 526f288d54fb214643d064662a56ba587810a0b2, provides actual display order, not proof of DSP signal flow:

```text
RF → GT → CM → PR → PA
  → [EQ if eq_pre_post != 0]
  → [PH if phaser_pre_post != 0]
  → [FL if flanger_pre_post != 0]
  → IR
  → [EQ if eq_pre_post == 0]
  → [PH if phaser_pre_post == 0]
  → [FL if flanger_pre_post == 0]
  → CH → DL → ER → RV → TR
```

RF Resonance Filter, GT Gate, CM Compressor, PR Preamp, PA Power Amp, IR Cabinet, EQ Equalizer, PH Phaser, FL Flanger, CH Chorus, DL Delay, ER Early Reflections, RV Reverb, TR Tremolo. Pre/post in GUI is relative to IR, not assumed preamp or amp. Three flags in packed TModulesData: eq_pre_post, phaser_pre_post, flanger_pre_post. Accessor headers identify preset offsets EQ_PREPOST=146, PHASER_PREPOST=149, FLANGER_PREPOST=150; module parameter enums EQ_PREPOST_POS=12, PHASER_PREPOST_POS=7, FLANGER_PREPOST_POS=7. Validate exact sender usage and DSP dispatch.

OWNER doubts TR last: actual DSP may place Tremolo before DL/ER/RV; old interface could be wrong. Trace actual sample dataflow including sends/returns, do not fix GUI or force order based on either assumption. Verify all 8 combinations of three pre/post bits; check ordering inside each group, bypass/tails and stereo/mono transitions.

## Tremolo anchor

[tremolo_setters.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/accessors/tremolo_setters.cc) blob afe25ff8c33ae5bbe766cf4a55eae7b450117332 and tremolo_setters.h: command module 10, enable module 4 index 9. Param positions: intensity=0, rate=1, LFO mod=2, MS/type=3, time lo=4, time hi=5, LFO type=6. TAP is NOT_SEND_POS in this setter; trace tempo pathway separately. Find module 10 dispatch and each coefficient/state write. Compare output multiplication and LFO with delay/reverb input/output, not simply call-site order.

## Evidence template per module

Track ID and parameter, STM32 descriptor/offset/encoding/range, byte/word order, DSP receive/dispatch address, destination storage, conversion function/address and constants, coefficient formula and precision, state memory/length, sample/block call sites and dataflow, bypass/reset/tails, test vectors and unresolved cases. Reconstructed implementation belongs in legacy_modules (historical reference; not retained in dev: `../../sharc-cces/source/legacy_modules/README.md`). Maintain per-module markdown notes here. Compare to actual firmware where feasible (CCES, dump or reproducible board/host oracle); current document contains no verified DSP coefficient formula or effect order.

## Feedback follow-up

[Feedback and LEDs](feedback-and-leds.md) identifies MCU I2S audio feedback, tuner computation on STM32 and IND_SRC (module 15) as semantic anchors for signal tap locations. [Firmware map](firmware-map.md) identifies foreground polling and command/update entry candidates. Runtime MISO likely unused by inspected MCU paths; no direct full-address TXSPI literal in initialized LDR SW, but indirect/DMA usage not excluded. Do not derive stage order from enum values.

## Follow-up — DSP receive and control entry table

SHARC runtime SPICTL=0x00024F10: 32-bit SPI slave, each MCU pair of 16-bit writes becomes one word. Receive/dispatch at 1259BC, table DM 660008+module (33 entries). [Full case map](command-dispatch.md) links MCU IDs to SW case/callee addresses; [SPI/IRQ evidence](spi-and-interrupts.md). This locates coefficient/control anchors, not sample-processing order. IND_SRC writes B7B03; TUNER_PROCESS switches clocks.
