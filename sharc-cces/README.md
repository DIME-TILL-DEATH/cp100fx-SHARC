# CP100FX SHARC: проект CrossCore Embedded Studio

Проект `cp100fx_sharc` для ADSP-21489; аппаратные варианты выбираются через `MONO_MODEL`, `STEREO_MODEL` или `DEV_BOARD`. Папка `sharc-cces/` — корень проекта CCES: `.project`, `.cproject`, `system.svc`, `source/`, `system/`, `tests/`.

**Состояние:** базовый аудиотракт DEV_BOARD PN_EB_V1A проверен владельцем: сигнал проходит через ADC → SHARC → DAC и слышен на выходе наушников. Текущая задача — разработка и оптимизация NAM inference; базовый audio path не менять. Standalone path использует master/expression gain и не является bit-exact bypass.

## Выбор аппаратного варианта

Тип платы задаётся compile-time макросом в `source/cp100fx_config.h`: `MONO_MODEL`, `STEREO_MODEL` или `DEV_BOARD`. Одновременно задаётся ровно один макрос; если ни один не задан, выбирается DEV_BOARD.

DEV_BOARD PN_EB_V1A: CLKIN 25 MHz; MCLK DAI_P08, BICK DAI_P06, LRCK DAI_P09; ADC SDTO DAI_P10 → SPORT3 RX; SPORT0 TX → DAI_P20 → DAC SDTI. Для MCLK нужна перемычка XP2-30 ↔ XP2-43. MONO/STEREO сохраняют legacy mapping; физическую схему серийных вариантов не смешивать с DEV_BOARD.

## NAM и память

Исходники NAM: `source/nam/`. Тесты: `tests/nam/`. План переноса NAM, kernel-ready binary format, Eigen replacement и порядок ядер описаны в [docs/nam-sharc-porting.md](../docs/nam-sharc-porting.md).

- Host converter принимает standalone A2 WaveNet и SlimmableContainer (явный `--variant lite|full`) и формирует N2 v1.
- N2 host file — little-endian octet stream; SHARC-side loader принимает `uint32_t` word buffer/count, поскольку ADSP-21489 использует 32-bit addressable words. SPI receiver must normalize octet groups into numeric words; shared transport is not yet implemented.
- A2-Full reference uses 23 independently bound layer-history rings plus a separate head ring so state can be placed across internal DM blocks. The reference layout fits alongside the current application (linker map and simulator; the rings must come from several translation units), see [a2-full-sharc-plan.md](../docs/nam/a2-full-sharc-plan.md).
- SDRAM MT48LC16M16 пока не используется: одна активная модель и её рабочее состояние размещаются во внутренней SRAM (~640 KiB).
- Очерёдность: общий reference → A2-Full SIMD/two-PE → A2-Lite → A1 → другие.

Первый оптимизированный target — A2-Full (8 каналов). Текущий DMA block остаётся 32 frames; вариант 64 frames (около 1.31 ms при текущей частоте) рассматривается отдельно после базовых замеров.

## SHARC NAM reference

[Nocaseguy / hx-stomp-nam](https://github.com/nocaseguy/hx-stomp-nam) — опубликованный NAM inference проект для ADSP-21469. Используем алгоритмические идеи и измерения по SIMD, PE scheduling, weight packing и memory scheduling; C/assembler исходники не копируем. Любую производительность проверяем на ADSP-21489.

## Сборка

CCES 2.12.1. Открыть каталог `sharc-cces/` как Existing Project. Для повторяемой локальной проверки NAM из корня репозитория запустить `.\run-nam-tests.ps1`. Скрипт выполняет host C/Python + UBSan, собирает основное приложение Debug/Release и отдельный streaming-layer harness Debug/Release. Release DXE для ручного запуска в ADSP-21489 Cycle Accurate Simulator находится в `../SHARC-NAM-tests/<run-id>/artifacts/cces-stream-layer/Release/cp100fx_sharc.dxe`. Сам симулятор скрипт не запускает; сборка DXE не считается прохождением target-теста. Подробный протокол — в [A2-Full plan](../docs/nam/a2-full-sharc-plan.md#cces-streaming-layer-target-harness-24122026).
