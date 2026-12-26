# Инструкции AI-агенту: CP100FX SHARC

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
- Следующий этап: проверка MAP и SDRAM на плате, IRQ/ABI, согласованный со STM32 model transfer, полный audio deadline. Не менять SPORT/DMA/SRU и block=32 без обоснования.
- Не восстанавливать удалённые SIMD/streaming-layer эксперименты, генератор fixture, отдельные test projects или старый runner. Не повторять закрытые проверки без изменений затронутого кода. Оставленные host regression tests и эталонный C нужны для будущих изменений. Cleanup не является новой target validation.

## Legacy firmware analysis (ветка legacy-firmware-analysis)

Текущая задача этой ветки — восстановление оригинальных MONO DSP-модулей. Начать с [docs/legacy_firmware/README.md](docs/legacy_firmware/README.md), вести доказательства там, реконструкции в [sharc-cces/source/legacy_modules](sharc-cces/source/legacy_modules/README.md). Использовать именно MONO схему и STM32 LDR/параметры. Не путать GUI order, гипотезы владельца и доказанный DSP dataflow. NAM и production audio остаются неизменными; их задачи выше относятся к интеграционной ветке. Не подключать legacy код к сборке без отдельного решения.

Дополнительный сравнительный источник: [Ultima U2 pinned d5828215](https://github.com/DIME-TILL-DEATH/ultima_u2_src/tree/d5828215fdbca7ad89335309e34c4568112802b3), [cross-reference](docs/legacy_firmware/ultima-cross-reference.md). Доказаны побитные/пословные совпадения 14 amp arrays и 18 ER/RV tables. Использовать для восстановления функций с проверкой против MONO LDR; не переносить вслепую Q, sample rate, mix, gain, effect order, buffer sizes или U2 source files. Отдельно маркировать source-assisted reconstruction и проверку оригинального бинарника. U2 read-only.

**Решение владельца по Delay (2026-12-26):** обнаруженное перезаписывание HPF результатом LPF в оригинальной обратной связи считать дефектом. Основная реконструкция должна использовать последовательный HPF→LPF, сохраняя наблюдаемое старое поведение только в явно диагностической функции для сравнения LDR. Не объявлять исправленный режим bit-exact и не распространять решение автоматически на другие модули. См. [Delay core](docs/legacy_firmware/delay-core-reconstruction.md).

**Решение владельца по вычислительному бюджету (2026-12-26):** для каждого восстановленного DSP-модуля сразу оценивать cycles/frame при 48 кГц, отдельно текущий C-референс и достижимую оптимизированную реализацию; фиксировать загрузку CCLK (400/450 MHz, отдельно реальная Fs DEV_BOARD), память и contention. Для 24 kHz ядер учитывать полный 48 kHz возврат, FIR accelerator отдельно, ветви смены параметров/очистки отдельно. Не выдавать оценки за target measurements, A2 Lite до замера только projection. Обновлять [compute-budget.md](docs/legacy_firmware/compute-budget.md) и воспроизводимый расчёт вместе с новыми ядрами; оценивать совместимость с A2 Full/Lite. NAM и production без изменений.

**Решение владельца: пресеты и ускорители (2026-12-26).** Планировать банк100 пресетов в локальной SDRAM DSP, каждый может содержать N2P1 A2 Full + IR8192 float32 + 1 КиБ параметров; горячие NAM/активные коэффициенты и DMA в SRAM. Не менять LDF/SPI до квалификации нового диапазона и согласования протокола. Сохранять Cabinet8192 на FIRA как цель; сравнивать IIRA и SIMD для каскадов параметрического EQ/Preamp/Master/Presence, измерять одновременно с NAM и FIRA, учитывать состояния и задержку. [План и расчёт памяти](docs/legacy_firmware/preset-memory.md).

**Решение владельца по структуре исходников (2026-12-26):** после восстановления алгоритмов выделить отдельные .c/.h для каждого эффекта и общие DSP utilities, без изменения математики; отдельный этап тестов/профилирования, не подключать автоматически к production.

**Решение владельца (2026-12-26): предварительный профиль A2 Full.** Fixed Noise Gate → FX PRE (Off/CM/RF/CH/FL/PH/EQ) → NAM A2 Full → IR player (8192 FIRA target) → FX POST (same selection) → one spatial slot (Off / DL+ER / one RV mode). Spatial position after POST, duplicate FX, channel adaptation are planning assumptions, not frozen product requirements. Do not sum every legacy effect for Full as a product target; retain all-effects scenario for historical/Lite sensitivity only. Continue reconstruction of ALL legacy modules. [Slot profile and budget](docs/legacy_firmware/full-slot-profile.md).

**Решение владельца (2026-12-26):** сейчас приоритет — восстановление алгоритмов, не оптимизация и не детальный пересчёт A2 Full/Lite. Для новых модулей достаточно грубой инженерной оценки текущего/оптимизированного cycles/frame; подробные измерения, contention и slot enumeration qualification отложены. Фиксировать старые странности и потенциальные баги в [legacy-bugs.md](docs/legacy_firmware/legacy-bugs.md); не исправлять автоматически, кроме уже согласованного Delay HPF→LPF. Noise Gate: сброс детектора при non-increasing magnitude и отрицательный gain при retrigger отмечены отдельно. Продолжить все legacy модули.

**Stage8A source structure:** separate module .c/.h in `sharc-cces/source/legacy_modules`, all three CCES source entries exclude this directory. Use `make -C sharc-cces/tests/legacy test` / `sanitize`, not old standalone header-only commands. PA fixed banks regenerated only from pinned MONO LDR. Do not treat source completion as target parity or connect to production until separately approved. [Status](docs/legacy_firmware/source-completion.md).
