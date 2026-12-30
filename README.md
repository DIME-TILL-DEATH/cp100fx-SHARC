# cp100fx-SHARC

Прошивка ADSP-21489 для CP100FX. [CCES project](sharc-cces/), STM32F405 управляет устройством, SHARC выполняет real-time DSP, AK4621 — стерео ADC/DAC.

## Текущее состояние dev

DEV_BOARD и MONO используют парный [SPI DSP3](docs/spi-control.md) с STM32 dev. A2-Full — реализованный профиль, Classic и A2-Light зарезервированы. STEREO на стороне STM32 сохраняет legacy LDR.

```text
ADC L → EQ1 → FX1 → NAM → Gate → IR → EQ2 → FX2 → RV (резерв) → Master/Expression → DAC L/R
```

EQ1/FX1/NAM/Gate работают с L; Gate получает sidechain исходного ADC L. IR преобразует mono в stereo; EQ2/FX2 работают stereo. EQ и назначаемые эффекты используют общий SRAM-пул, отдельные контексты и подготовку параметров вне ISR. Resonance Filter доступен только в FX1. RV не реализован. [DSP framework](docs/dsp-module-framework.md), [FX](docs/fx-modules.md), [Gate](docs/gate.md), [IR4096/FIRA](docs/ir-fira.md).

NAM A2-Full folded загружается из N2P1, IR — из PCM24. [Загрузка и активация](docs/control-architecture.md) не останавливают транспорт и не выделяют память в Audio ISR. Обычная сборка стартует без профиля и назначаемых FX. Baked NAM тест — отдельная opt-in сборка.

## Сборка и приёмка

[Холодный старт DEV_BOARD и MONO](docs/sharc-dsp.md): подготовить SPI Master Boot LDR для выбранной платы (Pangaea_CP100FX_NAM_DEV.ldr / Pangaea_CP100FX_NAM_MONO.ldr), установить в STM32 и обновить обе прошивки вместе. INFO DSP3 не совместим с прежним ABI. MASTER/EXPRESSION 127/127 при холодном старте; DXE можно заменить через CCES без сброса MCU.

Владелец подтвердил базовый DEV_BOARD startup 28.12.2026 и работу последующего парного DSP3 на устройстве. Точный SHA/состав комбинаций на стенде не зафиксирован. [Хост CI последнего функционального коммита](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/actions/runs/52629114376) успешен; это не подтверждает target MAP, worst-case timing или работу каждой комбинации.

Исторический baked NAM listening test: Peavey 5150 Full, 400 MHz, 1125746 блоков без измеренных нарушений deadline/DMA/MODE1, максимум 230444/262144 cycles (87,91%, без текущего dispatcher/FX). [Audio ISR](docs/nam/audio-isr.md), [MAP](docs/nam/production-memory.md), [ABI](docs/nam/trained-abi.md). Для нового полного тракта измерения необходимо повторить.

## Разработка

- [Независимая библиотека эффектов](effect-library/README.md) — алгоритмы и host regression; выбранные адаптеры подключены в CCES, остальные эффекты остаются независимыми.
- [NAM module](sharc-cces/source/modules/nam/README.md) и [host tools](tools/README.md).
- [Документация](docs/README.md) · [ROADMAP](ROADMAP.md) · [AGENTS](AGENTS.md) · [Handoff](Handoff.md).
- [STM32 repo](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx).

Базовая идея HX NAM от [nocaseguy](https://github.com/nocaseguy/hx-stomp-nam); [GPL notices](THIRD_PARTY_NOTICES.md).
