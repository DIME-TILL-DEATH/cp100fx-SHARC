# Инструкции AI-агенту: CP100FX SHARC

Контекст активной задачи текущей ветки — [Handoff.md](Handoff.md), общий план развития — [ROADMAP.md](ROADMAP.md). Постоянные технические сведения — в docs. Не дублировать историю профилей в инструкциях.

## Начало работы

1. Прочитать этот файл и [Handoff.md](Handoff.md).
2. Использовать [docs/README.md](docs/README.md) как индекс постоянной технической документации.
3. Перед изменением поведения изучить соответствующие исходники и связанные реализации STM32.

## Ведение Handoff

- Handoff.md — краткий контекст выполнения текущей задачи именно в рабочей ветке: цель, текущий статус, важные ограничения, блокеры и ближайший незавершённый шаг.
- В dev, пока нет активной задачи, оставить только статус ожидания интеграции feature-веток; не переносить в него их рабочие журналы и не начинать работы самостоятельно.
- При начале новой задачи в новой ветке заменить унаследованный Handoff её собственным контекстом. При завершении задачи перенести долговременные результаты и решения в соответствующую техническую документацию и/или ROADMAP; очистить устаревший рабочий контекст при интеграции.
- Обновлять Handoff заменой устаревшего текста, а не дописыванием хронологии. Держать минимальным для продолжения работы (обычно несколько коротких пунктов). Не дублировать AGENTS, ROADMAP, технические отчёты, логи, замеры и историю коммитов: давать ссылки на них по необходимости.

## Архитектура

CP100FX состоит из STM32F405 (управление устройством и периферией), ADSP-21489 SHARC (цифровая обработка аудио) и AK4621 (стерео ADC/DAC).

Базовый физический аудиотракт DEV_BOARD PN_EB_V1A подтверждён владельцем на реальном устройстве: после запуска SHARC из CCES в standalone-режиме и прошивки соответствующей STM32 firmware звук слышен на выходе наушников.

SHARC использует SPORT3 RX/DMA для приёма ADC-потока и SPORT0 TX/DMA для передачи в DAC. SRU маршрутизирует данные и тактовые сигналы между SPORT/PCG и DAI pins. DMA переносит данные между SPORT и памятью. Текущий базовый sample path применяет master/expression gain и не является bit-exact bypass.

## Аппаратные варианты

В `sharc-cces/source/cp100fx_config.h` выбирается ровно один вариант: `MONO_MODEL`, `STEREO_MODEL` или `DEV_BOARD`. Если явно не задан другой вариант, bring-up configuration использует DEV_BOARD. Одновременный выбор нескольких вариантов должен приводить к compile-time error.

DEV_BOARD соответствует схеме Pangea PN-2 Evaluation Board PN_EB_V1A:
- CLKIN 25 MHz;
- MCLK DAI_P08, BICK DAI_P06, LRCK DAI_P09;
- ADC SDTO DAI_P10 → SPORT3 RX;
- SPORT0 TX → DAI_P20 → DAC SDTI;
- MCLKI AK4621 связан с DAI_P08 перемычкой XP2 pin 30 ↔ pin 43;
- BICK/LRCK идут через RN11, serial data — через RN12.

Полная таблица: [docs/board-pinout.md](docs/board-pinout.md).

MONO/STEREO сохраняют legacy firmware mapping. Схемы этих серийных вариантов должны быть источником проверки физических назначений; не считать legacy mapping подтверждённой схемой.

## Карта исходников

- `cp100fx_config.h` — board selector, clocks, frame/slot settings.
- `cp100fx_app.c` — выбор standalone или штатного SPI startup/runtime flow и opt-in NAM callback.
- `cp100fx_platform.c` — platform init, ready/SPI and audio startup.
- `cp100fx_sru_data_routes.c` — codec data pins и PCG clock routes.
- `cp100fx_sru_spi_routes.c`, `cp100fx_spi_slave.c` — runtime SPIA slave.
- `cp100fx_audio_hw.c` — SPORT3 RX / SPORT0 TX, DMA, ISR, sample packing and permanent telemetry.
- `cp100fx_audio.c` — sample processing.
- `cp100fx_protocol.c` — startup/runtime parser.
- `sharc-cces/tests/` — host unit tests; не подтверждают периферию или работу на плате.

## Связь с STM32

STM32 firmware находится в [pangaea_cp100fx](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx).

Для DEV_BOARD:
- SHARC запускается через CCES;
- STM32 инициализирует доступную периферию и AK4621;
- STM32 не сбрасывает/загружает SHARC, ожидает постоянный низкий READY на PC15 для запуска AK4621 и не передаёт runtime SPI-команды DSP;
- STM32 I2S3 работает slave, тактовый master — SHARC PCG.

Для MONO/STEREO сохраняется штатный STM32-controlled SHARC boot и SPI protocol. Изменения общего протокола должны быть согласованы в обоих репозиториях.

## Правила разработки

- Не переносить pin map между платами без схемы.
- Различать факты исходника, расчёты и результаты, сообщённые владельцем.
- Не утверждать, что build/test/flash выполнены, если они не выполнялись.
- Не менять shared protocol или clock ownership только на одной стороне.
- Обновлять постоянную документацию вместе с изменениями поведения.
- Объединять связанные изменения в содержательные коммиты; не создавать коммит на каждый малый шаг.
- **Не просить пользователя присылать фрагменты исходников, объявления, функции или списки operand/clobber из файлов репозитория.** Сначала самостоятельно открыть актуальную версию нужного файла в рабочей ветке GitHub и изучить связанный код. Просить пользователя о данных допустимо только для локальных артефактов, которые отсутствуют в репозитории и недоступны инструментам (например, локальные логи сборки, generated assembly, simulator output или настройки конкретного CCES workspace).
- Если пользователь уже сообщил результат локальной команды или теста, использовать его как входные данные и не просить повторно то, что можно проверить по репозиторию.

## Авторитетные источники

- [ADSP-214xx Hardware Reference Manual](https://www.analog.com/media/en/dsp-documentation/processor-manuals/adsp-214xx_hwr_rev1.1.pdf?isDownload=true)
- [AK4621EF datasheet](https://www.akm.com/content/dam/documents/products/audio/audio-codec/ak4621ef/ak4621ef-en-datasheet.pdf)
- [ADI EE-243: Expert DAI](https://www.analog.com/media/en/technical-documentation/application-notes/EE243_rev7.pdf?isDownload=true)
- CCES-installed Example Browser/BSP and headers for the exact CCES version.

## NAM и real-time

- Folded-only A2-Full в штатных сборках; baseline/scheduled только opt-in comparison. Сохранять GPL attribution, N2P1, автоматическую folded-подготовку после load и обязательный reset. [ABI и численная точность](docs/nam/trained-abi.md).
- Один невложенный Audio ISR, остальные задачи polling, необязательный LED timer может быть отложен/пропущен. Никакого SPI, аллокаций, JSON, подготовки модели или конкурирующего NAM вызова в ISR. Сохранять IRQ mask raw ASM.
- [Audio instrumentation](docs/nam/audio-isr.md) постоянно включена, snapshot/reset из foreground. Планировать нагрузку по измеренному пику с резервом, не по симулятору. Сохранять SPORT/DMA/SRU и 32 frames.
- [Memory layout](docs/nam/production-memory.md): горячие данные только SRAM; SDRAM только cold staging после квалификации. Не переносить выводы горячего рестарта SRAM на SDRAM.
- Сохранять host oracle, converter/packer, loader/memory, comparison, audio/protocol и telemetry regression. Не восстанавливать закрытые одноразовые профили/runner и статические оценки без конкретной причины; ранние результаты доступны по pinned history.

## Independent effect library

Develop and verify each effect independently in sharc-cces/effect-library, outside CCES source roots. Explicit caller-owned state, no cross-effect calls or shared mutable state; common pure math/read-only constants allowed. Nominal Fs 48000 / half rate24000. Do not integrate into Audio ISR, dsp_chain, SPI, NAM or preset architecture until owner explicitly requests it. Preserve technical research results in docs/legacy_firmware; do not merge or archive the discarded research or integration branches. Historical test paths are evidence only, not runnable instructions; use the current effect-library tests. Historical references are not active implementation instructions.

Research index: [docs/legacy_firmware](docs/legacy_firmware/README.md); current decisions: [library-decisions](docs/legacy_firmware/library-decisions.md). Historical design experiments in docs/design are not approved architecture. Maintain standalone effect-library without firmware integration until explicit owner instruction.
