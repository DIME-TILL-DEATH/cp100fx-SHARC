# cp100fx-SHARC

Прошивка ADSP-21489 для CP100FX. Основной проект [sharc-cces/](sharc-cces/). STM32F405 управляет устройством, SHARC обрабатывает аудио, AK4621 — стерео ADC/DAC. Базовый аудиотракт DEV_BOARD PN_EB_V1A подтверждён владельцем на устройстве.

**NAM A2-Full:** A2-Full 8ch/23 layers, isolated CCES 2.12.1 Release ADSP-21489 Cycle Accurate Simulator PASS: 17444 checks, max abs error 1.19209289e-7, 8221 cycles/sample average, rounded maximum 8222, worst observed spare 31813 cycles/32-frame block (10.79%). Isolated SRAM map verified. Synthetic model and masked interrupts; production SRAM, IRQ/DMA and board deadline remain open.

- [Совместный запуск с STM32](docs/sharc-dsp.md) — обновить обе прошивки DEV_BOARD.
- [Карта памяти и проверка SDRAM](docs/nam/production-memory.md) — конфигурации CCES, размещение NAM, диагностика.
- [Legacy firmware analysis](docs/legacy_firmware/README.md) — восстановление оригинальных MONO DSP-модулей в отдельной ветке.
- [AGENTS.md](AGENTS.md) — инженерные правила.
- [Handoff.md](Handoff.md) — актуальное состояние.
- [ROADMAP.md](ROADMAP.md) — этапы развития.
- [docs/README.md](docs/README.md) — технические документы, включая [A2-Full](docs/nam/a2-full-sharc-plan.md) и [N2P1](docs/nam/a2-full-n2p1-format.md).
- [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) — GPL attribution HX adaptation.

Аппаратная база: [pinout](docs/board-pinout.md), [electrical/firmware guide](docs/sharc-electrical-and-firmware-guide.md), [STM32 ↔ SHARC protocol](docs/sharc-dsp.md).

STM32: [DIME-TILL-DEATH/pangaea_cp100fx](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx).
