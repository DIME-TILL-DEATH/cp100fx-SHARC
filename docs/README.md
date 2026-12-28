# Документация CP100FX SHARC

Документы описывают постоянную архитектуру, аппаратные варианты, связи между MCU/DSP, протокол и план реализации NAM.

| Документ | Назначение |
|---|---|
| [Архитектура управления](control-architecture.md) | Регистры модулей, добавление параметров, переключение NAM и приёмка |
| [AGENTS.md](../AGENTS.md) | Инженерные принципы, границы ответственности и карта исходников |
| [board-pinout.md](board-pinout.md) | DEV_BOARD PN_EB_V1A: pin map и перемычки |
| [sharc-electrical-and-firmware-guide.md](sharc-electrical-and-firmware-guide.md) | Электрическая архитектура, питание, codec/clock ownership и firmware |
| [spi-control-v1.md](spi-control-v1.md) | Первый SPI-транспорт, управление, телеметрия и проверка стенда |
| [sharc-dsp.md](sharc-dsp.md) | Запуск DEV_BOARD, восстановление и архив протокола MONO/STEREO |
| [nam-sharc-porting.md](nam-sharc-porting.md) | Текущая NAM architecture, N2/N2P1, ограничения и production integration |
| [nam/production-memory.md](nam/production-memory.md) | Размещение NAM, границы SRAM, проверенная Release MAP, SDRAM и проверка DXE |
| [nam/trained-abi.md](nam/trained-abi.md) | Folded, сравнительные ядра, trained parity и ABI contract |
| [dsp-module-framework.md](dsp-module-framework.md) | Static DSP chain, module contract, NAM lifecycle and acceptance |
| [nam/audio-isr.md](nam/audio-isr.md) | Baked NAM listening test, persistent Audio ISR measurement and foreground telemetry API |
| [nam/a2-full-n2p1-format.md](nam/a2-full-n2p1-format.md) | N2P1 image format, фиксированные адреса, проверка и загрузка |
| [nam/a2-binary-format-v1.md](nam/a2-binary-format-v1.md) | N2 v1: 40-byte 32-bit header, A2 shape validation, CRC and target-side loader |
| [nam/a2-lite-math-mapping.md](nam/a2-lite-math-mapping.md) | A2-Lite math graph, Core weight contract, memory sizing and SHARC optimization questions |
| [PN_FXS_V3A-circuit.PDF](PN_FXS_V3A-circuit.PDF) | Схема серийной платы Rev. 3A; не является схемой DEV_BOARD |

Контекст активной задачи текущей ветки: [../Handoff.md](../Handoff.md). План развития: [../ROADMAP.md](../ROADMAP.md).

## Связанный STM32 репозиторий

[DIME-TILL-DEATH/pangaea_cp100fx](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx).

Ключевые файлы:
- [main.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/main.cc)
- [periphery/sharc.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/periphery/sharc.cc)
- [periphery/gpio.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/periphery/gpio.cc)
- [periphery/codec.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/periphery/codec.cc)
- [tasks/sharc_task.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/tasks/sharc_task.cc)

## Внешние технические источники

- [ADSP-214xx Hardware Reference Manual](https://www.analog.com/media/en/dsp-documentation/processor-manuals/adsp-214xx_hwr_rev1.1.pdf?isDownload=true)
- [ADSP-21489](https://www.analog.com/en/products/ADSP-21489.html)
- [ADSP-21469](https://www.analog.com/en/products/ADSP-21469.html)
- [AK4621EF datasheet](https://www.akm.com/content/dam/documents/products/audio/audio-codec/ak4621ef/ak4621ef-en-datasheet.pdf)
- [ADI EE-243: Expert DAI](https://www.analog.com/media/en/technical-documentation/application-notes/EE243_rev7.pdf?isDownload=true)

## Legacy research and independent effects

- [MONO firmware research results](legacy_firmware/README.md) — technical findings, original LDR evidence and historical estimates; no dependency on research branches.
- [Current library decisions](legacy_firmware/library-decisions.md) — agreed boundaries and outstanding qualification.
- [Future design notes](design/README.md) — not production architecture.
- [Independent effect library](../sharc-cces/effect-library/README.md) — maintained algorithms and isolated tests.
