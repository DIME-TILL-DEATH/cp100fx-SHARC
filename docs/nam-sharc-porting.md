# NAM → SHARC: архитектура и текущий план

Цель — real-time NAM на ADSP-21489 без изменения подтверждённого аудиотракта DEV_BOARD. A2-Full 8ch/23 layers, isolated CCES 2.12.1 Release ADSP-21489 Cycle Accurate Simulator PASS: 17444 checks, max abs error 1.19209289e-7, 8221 cycles/sample average, rounded maximum 8222, worst observed spare 31813 cycles/32-frame block (10.79%). Isolated SRAM map verified. Synthetic model and masked interrupts; production SRAM, IRQ/DMA and board deadline remain open. [A2-Full результаты](nam/a2-full-sharc-plan.md).

## Поток модели

ПК: JSON/topology/sample rate/weights validation → [N2 v1](nam/a2-binary-format-v1.md) Core-order reference/Lite или [N2P1](nam/a2-full-n2p1-format.md) prepacked Full. STM32F405: приём/хранение и передача образа; согласовать bulk transport, numeric word assembly и lane order, не считать IR/preset packet готовым NAM transport ([protocol](sharc-dsp.md)). SHARC: staging вне hot диапазонов, complete CRC/shape/address validation, load/reset/safe activation. Один активный model, exclusive ownership, no JSON/filesystem, allocation, blocking SPI or weight repacking in callback. Keep SPORT/DMA/SRU and 32 frames.

## Память и производительность

ADSP-21489/21469: 450 MHz-class two-PE SHARC SIMD, 5 Mbit SRAM, different external interfaces. HX NAM hot operands internal; HX Stomp SDRAM belongs to LPC4350, not SHARC. CP100FX MT48LC16M16 cold/staging only after verifying exact package (176-lead schematic), wiring/controller, linker, DMA visibility and worst-case latency; no external hot data without measured deadline. HX-style opposed banks1/3, Block2 scratch/MODEL, code Block0, fixed ring layout and paired MAC. GPL-3.0-only [HX adaptation](https://github.com/nocaseguy/hx-stomp-nam); [attribution](../THIRD_PARTY_NOTICES.md).

## Исходники и этапы

`sharc-cces/source/nam/`: independent reference, scalar for Lite, N2 loader, host converters/packer, `pipeline/` validated ASM/ABI and loader linked in all [application builds](nam/production-memory.md), inference disabled. Host regression tests retained; old target projects/runner/failed SIMD retired ([history](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/tree/b01bc07e191fd6696a3228c5e411615795f15c47)). Reference compared with [NeuralAmpModelerCore](https://github.com/sdatkinson/NeuralAmpModelerCore). Do not use simulated instruction count instead of measured cycle count, or isolated result instead of hardware deadline. Next production MAP/SDRAM verification, IRQ/STM32/real model/audio validation, then Lite separate 3ch schedule, A1 and further. [ROADMAP](../ROADMAP.md).
