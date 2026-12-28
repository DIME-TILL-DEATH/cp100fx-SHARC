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

В `sharc-cces/source/config.h` выбирается ровно один вариант: `MONO_MODEL`, `STEREO_MODEL` или `DEV_BOARD`. Если явно не задан другой вариант, bring-up configuration использует DEV_BOARD. Одновременный выбор нескольких вариантов должен приводить к compile-time error.

DEV_BOARD соответствует схеме Pangea PN-2 Evaluation Board PN_EB_V1A:
- CLKIN 25 MHz;
- MCLK DAI_P08, BICK DAI_P06, LRCK DAI_P09;
- ADC SDTO DAI_P10 → SPORT3 RX;
- SPORT0 TX → DAI_P20 → DAC SDTI;
- MCLKI AK4621 связан с DAI_P08 перемычкой XP2 pin 30 ↔ pin 43;
- BICK/LRCK идут через RN11, serial data — через RN12.

Полная таблица: [docs/board-pinout.md](docs/board-pinout.md).

MONO_MODEL сверен с PN_FX_V2B_Mod01 по CLKIN, аудио, SPI и READY. Для STEREO сохраняется старый LDR в STM32.

## Карта исходников

- `config.h` — board selector, clocks, frame/slot settings.
- `cp100fx_app.c` — startup и audio callback. Новые имена файлов без префикса cp100fx_.
- `board/` — platform, SRU и SPIA DMA.
- `control/` — wire.h, регистры и автомат обмена.
- `memory/` — SDRAM и защита конфигураций.
- `audio/` — SPORT, ISR, gain и измерители.
- `dsp/dsp_chain.c` и `dsp/dsp_nam.c` — цепочка и NAM lifecycle.

- `sharc-cces/tests/` — host unit tests; не подтверждают периферию или работу на плате.

## Связь с STM32

STM32 firmware находится в [pangaea_cp100fx](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx).

DEV_BOARD и MONO используют [парный запуск](docs/sharc-dsp.md). При старте STM32 загружает LDR один раз. Через 64 аудиоблока SHARC готовит SPI и опускает READY. STM32 проверяет INFO и пишет MASTER.PARAMS без чтения. На холодном старте оба уровня 127. Для отладки перезапускать только SHARC через CCES с сохранением последней пары в STM32. Синхронизировать изменения в обоих репозиториях.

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

- [DSP module framework](docs/dsp-module-framework.md): fixed in-place float blocks, no allocation/reorder; single-word requests applied by ISR at block boundary. NAM hard-off releases CPU; dry monitor does not. Runtime re-enable warms live input inside normal audio blocks, never calls raw reset in foreground while DMA active.

## Independent effect library

Develop and verify each effect independently in sharc-cces/effect-library, outside CCES source roots. Explicit caller-owned state, no cross-effect calls or shared mutable state; common pure math/read-only constants allowed. Nominal Fs 48000 / half rate24000. Do not integrate into Audio ISR, dsp_chain, SPI, NAM or preset architecture until owner explicitly requests it. Preserve technical research results in docs/legacy_firmware; do not merge or archive the discarded research or integration branches. Historical test paths are evidence only, not runnable instructions; use the current effect-library tests. Historical references are not active implementation instructions.

Research index: [docs/legacy_firmware](docs/legacy_firmware/README.md); current decisions: [library-decisions](docs/legacy_firmware/library-decisions.md). Historical design experiments in docs/design are not approved architecture. Maintain standalone effect-library without firmware integration until explicit owner instruction.
