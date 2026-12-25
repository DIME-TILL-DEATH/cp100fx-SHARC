# Инструкции AI-агенту: CP100FX SHARC

> [Audio ISR / baked NAM](docs/nam/audio-isr.md): feature/nam-audio-isr from dev e4edee4. Release bench opt-in baked Peavey 5150 Full (local ignored fixture, CRC E9506891), mono selected ADC to dual mono DAC. Folded loader, prewarm before DMA; permanent C-handler instrumentation and coherent foreground snapshot/reset. Owner confirmed audible NAM and long warm-restart run (same executable as ac38b38): status=2, CRC E9506891, 1125746 blocks (737.77 s of nominal audio), all measured deadline, DMA, MODE1 and clip counters zero. Near-return handler max 230414/262144 cycles (87.90%, 31730 spare); retain 230444 as worst observed across both runs. First run's single DMA/late-entry anomaly did not recur; cause unknown. Standalone audio stability check passed, current MAP inspection pending. Normal configs without test flag remain gain-only; no STM32 protocol change.

> Folded is the sole normal-build A2-Full path; nam_pipeline_load() prepares it automatically, then caller resets before processing. Baseline/scheduled are comparative-profile only. Baked standalone audio dispatch now implemented on feature/nam-audio-isr; production model transport pending. Keep one nonnested audio ISR, polling elsewhere; noncritical LED timer may be delayed/dropped. See [policy](docs/nam/trained-abi.md#accepted-integration-policy-and-merge-boundary).

> [Trained A2-Full / IRQ ABI](docs/nam/trained-abi.md): owner confirmed isolated target PASS v3 at bbee023 (672 blocks, CRC D21B657F, folded max 227805 cycles, error vs baseline 6.14673e-8, no MODE1 failures). Folded selected for normal builds; baseline/scheduled profile-only. Test flags removed. Practical ISR/deadline validation passed for standalone baked Release; production transport and current MAP remain pending.

## Начало работы

1. Прочитать этот файл и [Handoff.md](Handoff.md).
2. Использовать [docs/README.md](docs/README.md) как индекс постоянной технической документации.
3. Перед изменением поведения изучить соответствующие исходники и связанные реализации STM32.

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
- `cp100fx_app.c` — выбор standalone или штатного SPI startup/runtime flow.
- `cp100fx_platform.c` — platform init, ready/SPI and audio startup.
- `cp100fx_sru_data_routes.c` — codec data pins и PCG clock routes.
- `cp100fx_sru_spi_routes.c`, `cp100fx_spi_slave.c` — runtime SPIA slave.
- `cp100fx_audio_hw.c` — SPORT3 RX / SPORT0 TX, DMA, ISR, sample packing.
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

## NAM: актуальная граница разработки

- A2-Full 8ch/23 layers, isolated CCES 2.12.1 Release ADSP-21489 Cycle Accurate Simulator PASS: 17444 checks, max abs error 1.19209289e-7, 8221 cycles/sample average, rounded maximum 8222, worst observed spare 31813 cycles/32-frame block (10.79%). Isolated SRAM map verified. Synthetic model and masked interrupts; production SRAM, IRQ/DMA and board deadline remain open. [Результаты](docs/nam/a2-full-sharc-plan.md).
- Сохранять HX-style ASM/ABI и N2P1; `sharc-cces/source/nam/pipeline/` включён в Debug, Release и SDRAM через `sharc-cces/cp100fx.ldf`. [Карта памяти](docs/nam/production-memory.md). GPL-3.0-only attribution сохраняется.
- Следующий этап: проверка актуальной MAP, согласованный со STM32 model transfer и безопасная активация модели; повторная проверка deadline после изменения тракта. Не менять SPORT/DMA/SRU и block=32 без обоснования.
- Не восстанавливать удалённые SIMD/streaming-layer эксперименты, генератор fixture, отдельные test projects или старый runner. Не повторять закрытые проверки без изменений затронутого кода. Оставленные host regression tests и эталонный C нужны для будущих изменений. Cleanup не является новой target validation.
