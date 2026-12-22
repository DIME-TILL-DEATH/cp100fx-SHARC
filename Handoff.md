# HANDOFF — CP100FX SHARC

Короткое состояние между сессиями. В начале работы прочитать вместе с [docs/AGENTS.md](docs/AGENTS.md). Подробности и схема — в [docs/](docs/README.md).

**Дата состояния:** 2026-12-22  
**Репозиторий/ветка:** `DIME-TILL-DEATH/cp100fx-SHARC` / `test/standalone-bringout`  
**Этап:** первичное тестирование проходного аудиотракта на CP100FX Rev. 3A. DSP-эффекты пока вне scope.

## Цель текущего этапа

Подтвердить физический тракт AK4621 ADC → ADSP-21489 SPORT/DMA → AK4621 DAC на стерео 24-bit audio. Сначала такты и корректный формат данных, затем стабильное прохождение звука. Не начинать DSP-эффекты, SDRAM или SPI boot до подтверждения этого этапа.

## Текущее состояние кода

- В `sharc-cces/source/cp100fx_config.h`: `CP100FX_STANDALONE_BRINGUP=1`, `CP100FX_BRINGUP_MASTER_VOLUME=32`, целевые параметры 48 kHz / 24 bit.
- В standalone-ветке `cp100fx_app.c` не ждёт startup presets и не обслуживает runtime SPI. `cp100fx_platform_init_safe()` всё ещё настраивает runtime SPI pins/peripheral, но основной цикл не опрашивает SPI.
- Запускаются PCG clocks и SPORT3 RX / SPORT0 TX ping-pong DMA. Callback вызывает `cp100fx_process_block()`.
- Это volume-scaled stereo pass-through, не bit-exact bypass: master=32/127, expression=127/127. Для unity gain нужно отдельное осознанное изменение/настройка.
- Runtime SPI/protocol код сохранён в не-standalone ветке и сейчас не является критерием pass-through этапа.
- SDRAM не инициализируется; все buffers должны оставаться во внутренней памяти.
- В коде есть сборка Debug/Release; прежние записи указывают 0 warnings, но перед новой правкой/передачей проверить фактическую сборку локально.

## Важное взаимодействие с текущим STM32 firmware

Reference: [pangaea_cp100fx, dev](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/tree/dev).

Текущий проверенный `main.cc` STM32 по-прежнему выполняет `SHARC_StartupLoad()`, затем `CODEC_Start()`, затем `SHARC_LoadAllData()`. `SHARC_LoadAllData()` ждёт falling-edge ready на PB9. В standalone SHARC ready остаётся idle-high и не генерируется, поэтому STM32 после инициализации кодека, вероятно, зависнет на ожидании первого ready. Это не мешает автономному DSP-коду продолжать DMA, но это **не** означает, что STM32 работает только как инициализатор кодека. Если на стенде используется изменённая локальная STM32-прошивка, сверить её с текущей веткой и зафиксировать отдельно.

STM32 источники:
- [main.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/main.cc)
- [sharc.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/periphery/sharc.cc)
- [codec.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/periphery/codec.cc)
- [gpio.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/periphery/gpio.cc)

## Аппаратная проверка

- В `Hardware_test_checklist.md` отмечены `+` для базовых проверок отладчика 1.1–1.3. Остальные результаты оставлять как есть; аудиопроход и измерения тактов пока не считать подтверждёнными.
- Ожидаемые настройки SHARC: MCLK 24.576 MHz (DAI_P08), BICK 3.072 MHz (DAI_P05), LRCK 48 kHz (DAI_P09), 2×32-bit slots, 24-bit data. Это расчётные значения из конфигурации, не измеренный факт.
- Открытый вопрос: STM32 `CODEC_Start()` пишет AK4621 `0xA265`. Интерпретацию DFS/CKS и фактическую частоту нужно подтвердить по AK4621 datasheet и измерением LRCK. Не менять clock plan на основании одного комментария.
- Также подтвердить I2S edge/phase, channel order, sign extension/slot alignment, RX/TX DMA half-buffer ownership, отсутствие underrun/overrun и аналоговый уровень.
- SPI runtime, SPI Master Boot и SDRAM отложены.

## Варианты аппаратной конфигурации и текущая задача

Создана ветка `test/standalone-bringout` от актуальной `dev`. В `sharc-cces/source/cp100fx_config.h` введён compile-time selector: `MONO_MODEL`, `STEREO_MODEL`, `DEV_BOARD` (по умолчанию, если не задан другой). Должен быть выбран ровно один вариант.

На этой стадии selector задаёт только тип сборки. Различающиеся назначения выводов и прочее variant-specific поведение ещё не реализованы. Не считать текущие pin routes автоматически подходящими для MONO/STEREO/DEV_BOARD до анализа соответствующих схем.

Фактическая последовательность SHARC init и открытые вопросы по STM32/AK4621 записаны в [docs/bring-up-pass-through.md](docs/bring-up-pass-through.md). Изменения последовательности инициализации, pin maps и SPI/codec setup в этой задаче не выполнялись.

## Быстрые точки входа

- [Текущий bring-up](docs/bring-up-pass-through.md)
- [Схема и electrical guide](docs/sharc-electrical-and-firmware-guide.md)
- [Протокол STM32 ↔ SHARC](docs/sharc-dsp.md)
- [Чек-лист железа](Hardware_test_checklist.md)
- [CCES build/source map](sharc-cces/README.md)

## Сборка и тесты

CCES 2.12.1, проект `sharc-cces/`, Debug/Release. Для target build использовать установленный CCES/cc21k и проверить map/linker output. Host tests:
```sh
cc -std=c99 -Wall -Wextra -Werror -pedantic sharc-cces/source/cp100fx_audio.c sharc-cces/tests/test_cp100fx_audio.c -o /tmp/cp100fx-audio-test
/tmp/cp100fx-audio-test
cc -std=c99 -Wall -Wextra -Werror -pedantic sharc-cces/source/cp100fx_audio.c sharc-cces/source/cp100fx_protocol.c sharc-cces/tests/test_cp100fx_protocol.c -o /tmp/cp100fx-protocol-test
/tmp/cp100fx-protocol-test
```
Host tests do not validate SPORT/PCG/DMA or real audio.

## Правила handoff

В конце многошаговой работы обновить только фактический статус, измерения, воспроизводимые шаги и следующий конкретный тест. Не копировать сюда подробную схему/протокол. Не делать коммит без запроса владельца.
