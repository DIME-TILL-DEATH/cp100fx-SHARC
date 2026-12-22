# Инструкции AI-агенту: CP100FX SHARC

## Начало каждой задачи

1. Прочитать этот файл и `Handoff.md` в корне.
2. Для текущего этапа открыть [bring-up: проходной звук](bring-up-pass-through.md) и [чек-лист железа](../Hardware_test_checklist.md).
3. Читать остальные документы и исходники только по области задачи. Не загружать весь проект в контекст без необходимости.

## Проект и границы текущего этапа

CP100FX: STM32F405 управляет устройством, ADSP-21489 SHARC обрабатывает аудио, AK4621 — stereo ADC/DAC. Текущий bring-up идёт на DEV_BOARD PN_EB_V1A; серийные варианты — MONO_MODEL и STEREO_MODEL. Сейчас приоритет — первичная проверка физического аудиотракта ADC → SHARC → DAC в режиме pass-through. Не начинать реализацию DSP-эффектов, SDRAM или SPI boot, пока владелец не подтвердит прохождение текущего этапа.

Текущая SHARC-сборка по умолчанию использует `CP100FX_STANDALONE_BRINGUP=1`: старт без startup-потока STM32, аудиотакты и SPORT/DMA запускаются автономно. Это **не** означает, что STM32 firmware переведена в standalone-режим: текущий код Pangaea всё ещё пытается загрузить DSP и передать preset-ы. См. раздел «STM32: важное поведение» ниже.

Текущая обработка — stereo 24-bit sample path с программным master/expression gain, не bit-exact bypass. При значении master volume 32/127 сигнал масштабируется. Не называйте это unity/transparent bypass.

## Типы аппаратной конфигурации

В `sharc-cces/source/cp100fx_config.h` выбирается ровно один тип проекта: `MONO_MODEL`, `STEREO_MODEL` или `DEV_BOARD`. Если ни один макрос не задан в compiler preprocessor settings, временным default для bring-up является `DEV_BOARD`. Несколько одновременно заданных типов должны приводить к compile-time error.

`DEV_BOARD` pin/clock map для схемы PN_EB_V1A описан в [board-pinout.md](board-pinout.md) и реализован в SHARC source: BICK DAI_P06, LRCK DAI_P09, MCLK DAI_P08 с перемычкой на MCLKI, CLKIN 25 MHz. `MONO_MODEL`/`STEREO_MODEL` сохраняют legacy mapping; до получения их схем считать его firmware reference, а не подтверждённой распиновкой.

## Карта документов

- [bring-up-pass-through.md](bring-up-pass-through.md) — актуальная цель, сигнальный путь, режим сборки, ограничения и план первичной проверки.
- [board-pinout.md](board-pinout.md) — краткая распиновка DEV_BOARD PN_EB_V1A, отличия от текущего MONO/STEREO firmware map и необходимые перемычки.
- [board-pinout.md](board-pinout.md) — актуальная распиновка DEV_BOARD PN_EB_V1A и jumper.
- [sharc-electrical-and-firmware-guide.md](sharc-electrical-and-firmware-guide.md) — электрический справочник серийной Rev. 3A, питание, AK4621, тактирование и аппаратные допущения. Использовать для решений по плате.
- [sharc-dsp.md](sharc-dsp.md) — фактический STM32→SHARC протокол, отправители, размеры пакетов и runtime управление.
- [PN_FXS_V3A-circuit.PDF](PN_FXS_V3A-circuit.PDF) — схема серийной Rev. 3A; для DEV_BOARD использовать переданную PN_EB_V1A и сводку `board-pinout.md`.
- [../Hardware_test_checklist.md](../Hardware_test_checklist.md) — журнал аппаратных проверок. Не менять отметки без результата от владельца/стенда.
- [../Handoff.md](../Handoff.md) — короткое состояние на текущую сессию.

## Карта исходников SHARC

- `sharc-cces/source/cp100fx_config.h` — параметры платы, частоты и compile-time режимы.
- `cp100fx_app.c` — выбор standalone или SPI startup/runtime flow.
- `cp100fx_platform.c` — инициализация платформы, ready/SPI receive, запуск аудио DMA.
- `cp100fx_sru_data_routes.c` — codec data pins, PCG clock routes, ready pin.
- `cp100fx_sru_spi_routes.c`, `cp100fx_spi_slave.c` — runtime SPIA slave.
- `cp100fx_audio_hw.c` — SPORT3 RX / SPORT0 TX, ping-pong DMA, ISR и упаковка 24-bit samples.
- `cp100fx_audio.c` — текущая обработка sample и gain.
- `cp100fx_protocol.c` — startup/runtime parser; в standalone-пути сейчас не используется.
- `sharc-cces/tests/` — host unit tests; они не доказывают работу периферии на плате.

## STM32: источник истины для управления

Репозиторий: [DIME-TILL-DEATH/pangaea_cp100fx](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx), ветка `dev`. Считать его read-only reference, если задача явно не включает изменения STM32.

Начинать с:
- [main.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/main.cc) — порядок startup.
- [sharc.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/periphery/sharc.cc) — SPI2, reset, загрузчик, ready pacing, preset/IR и параметры.
- [gpio.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/periphery/gpio.cc) — PA0 reset, PA1 CS, PB9 feedback, SPI pins и EXTI.
- [codec.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/periphery/codec.cc) — AK4621 register writes.
- [sharc_task.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/tasks/sharc_task.cc) — сериализация runtime-команд.
- [module_parameter.h](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/module_parameter.h) — module addresses.
- [preset.h](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/preset.h) — preset data layout.
- [options.mk](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/options.mk) — текущая compile-time конфигурация MONO/STEREO.

Не выводить поведение STM32 из документации SHARC, если можно проверить исходник. Протокол и фактические размеры пакетов должны сверяться с `sharc.cc`.

## Правила разработки и доказательности

- Разделять: **подтверждено исходником**, **задано владельцем**, **расчётное ожидание**, **измерено на плате**. Не повышать статус предположения без осциллограммы/логического анализатора/отчёта владельца.
- Текущий приоритет — стабильный аудиопроход. Не расширять scope на эффекты, boot или SDRAM без явного запроса.
- Не менять схему/пины/clock ownership по догадке. Сверять PDF, ADSP-214xx HRM, AK4621 datasheet и установленную версию CCES/BSP.
- Не считать host tests или успешную CCES-сборку доказательством работы DMA, SPORT, PCG, SPI или аналогового тракта.
- После изменения поведения обновлять только затронутые документы и `Handoff.md`; не дублировать весь справочник в handoff.
- Сохранять локальный стиль и минимальный объём изменений. Не делать отдельные коммиты на каждый шаг; группировать связанные изменения.
- Не создавать коммиты без явного запроса владельца. Не заявлять, что тест/измерение выполнено, если оно не выполнялось.

## Интернет-источники

- [ADSP-214xx Hardware Reference Manual](https://www.analog.com/media/en/dsp-documentation/processor-manuals/adsp-214xx_hwr_rev1.1.pdf?isDownload=true)
- [ADSP-21489 product page](https://www.analog.com/en/products/adsp-21489.html)
- [AK4621EF datasheet](https://www.akm.com/content/dam/documents/products/audio/audio-codec/ak4621ef/ak4621ef-en-datasheet.pdf)
- [ADI EE-243: Expert DAI](https://www.analog.com/media/en/technical-documentation/application-notes/EE243_rev7.pdf?isDownload=true)
- CCES-installed Example Browser/BSP and headers for the exact CCES version are authoritative for register/API details. Online snippets are supporting references, not a substitute.
