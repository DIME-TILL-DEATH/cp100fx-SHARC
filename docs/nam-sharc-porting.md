# NAM → SHARC: архитектура и текущий план

A2-Full folded подтверждён в реальном аудиотракте DEV_BOARD. [Аудио и загрузка DSP](nam/audio-isr.md), [численная проверка и ABI](nam/trained-abi.md), [карта памяти](nam/production-memory.md). Следующая задача — транспорт/активация STM32.

## Поток модели

ПК: JSON/topology/sample rate/weights validation → [N2 v1](nam/a2-binary-format-v1.md) Core-order reference/Lite или [N2P1](nam/a2-full-n2p1-format.md) prepacked Full. STM32F405: приём/хранение и передача образа; согласовать bulk transport, numeric word assembly и lane order, не считать IR/preset packet готовым NAM transport ([protocol](sharc-dsp.md)). SHARC: staging вне hot диапазонов, complete CRC/shape/address validation, load/reset/safe activation. Один активный model, exclusive ownership, no JSON/filesystem, allocation, blocking SPI or weight repacking in callback. Keep SPORT/DMA/SRU and 32 frames.

## Память и производительность

DEV_BOARD ADSP-21489 (-4B, 400 MHz), two-PE SHARC SIMD, 5 Mbit SRAM, different external interfaces. HX NAM hot operands internal; HX Stomp SDRAM belongs to LPC4350, not SHARC. CP100FX MT48LC16M16 cold/staging only after verifying exact package (176-lead schematic), wiring/controller, linker, DMA visibility and worst-case latency; no external hot data without measured deadline. HX-style opposed banks1/3, Block2 scratch/MODEL, code Block0, fixed ring layout and paired MAC. GPL-3.0-only [HX adaptation](https://github.com/nocaseguy/hx-stomp-nam); [attribution](../THIRD_PARTY_NOTICES.md).

## Исходники и этапы

`sharc-cces/source/modules/nam/`: runtime и folded ASM/ABI + N2P1 loader в pipeline; независимые reference, scalar для Lite и N2 v1 reader в reference (исключены из CCES). Host converters/packer и локальные генераторы — в корневом [tools/](../tools/README.md). Opt-in baked listening подтверждён, штатная сборка без модели стартует gain-only; runtime transport реализован, его аппаратная квалификация впереди. Baseline/scheduled оставлены в сравнительном профиле. [ROADMAP](../ROADMAP.md).
