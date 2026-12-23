# HANDOFF — CP100FX SHARC

Краткий постоянный контекст проекта. Правила разработки и навигация: [docs/AGENTS.md](docs/AGENTS.md). Архитектура и аппаратная база: [docs/](docs/README.md).

**Репозиторий:** [cp100fx-SHARC](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC)  
**Связанный репозиторий:** [pangaea_cp100fx](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx)  
**Основная интеграционная ветка:** `dev`

## Назначение и архитектура

- STM32F405 управляет устройством, UI, настройками и периферией.
- ADSP-21489 выполняет цифровую обработку аудио.
- AK4621 — стерео ADC/DAC.
- SHARC получает ADC stream через SPORT3 RX/DMA, обрабатывает блоки в памяти и передаёт их через SPORT0 TX/DMA в DAC.
- SRU связывает SPORT/PCG и физические DAI pins; DMA переносит слова между SPORT и памятью.
- DSP-эффекты и интеграция штатного runtime-протокола развиваются поверх работающего базового аудиотракта.

## Подтверждённое состояние

На DEV_BOARD PN_EB_V1A владелец подтвердил слышимый аудиосигнал на выходе наушников после прошивки STM32 и запуска SHARC из CCES в standalone-режиме. Это подтверждает работоспособность базового физического тракта AK4621 ADC → SHARC → AK4621 DAC на стенде.

Текущая standalone-обработка использует master/expression gain; это gain-scaled pass-through, а не bit-exact bypass. При изменении gain учитывать фактический коэффициент масштабирования.

## Постоянная аппаратная база DEV_BOARD PN_EB_V1A

- SHARC: ADSP-21489, CLKIN 25 MHz.
- Codec: AK4621, serial control mode.
- SHARC clocks: MCLK DAI_P08, BICK DAI_P06, LRCK DAI_P09.
- Audio data: ADC SDTO → DAI_P10 → SPORT3 RX; SPORT0 TX → DAI_P20 → DAC SDTI.
- Для MCLK требуется перемычка XP2 pin 43 (DAI_P08) ↔ XP2 pin 30 (MCLKI).
- BICK/LRCK проходят через RN11; SDTO/SDTI — через RN12.
- DEV_BOARD pin map и отличия от legacy MONO/STEREO firmware mapping: [docs/board-pinout.md](docs/board-pinout.md).
- Подробная электрическая информация: [docs/sharc-electrical-and-firmware-guide.md](docs/sharc-electrical-and-firmware-guide.md).

## Связь STM32 ↔ SHARC

DEV_BOARD работает в режиме, где SHARC загружается/запускается из CCES, а STM32 инициализирует доступную периферию и AK4621. STM32 не должен сбрасывать или загружать SHARC, ждать его READY handshake либо отправлять runtime SPI-команды в этом режиме.

Для MONO/STEREO сохраняется штатный STM32-controlled boot и SPI protocol. Эти варианты имеют legacy firmware pin mapping; до сверки с актуальными схемами не считать его подтверждённой физической распиновкой.

Протокол и его структуры описаны в [docs/sharc-dsp.md](docs/sharc-dsp.md).

## Конфигурация и исходники

- `sharc-cces/source/cp100fx_config.h` — board selector, clocks, sample/slot parameters, standalone option.
- `cp100fx_app.c` / `cp100fx_platform.c` — startup и платформенная инициализация.
- `cp100fx_sru_data_routes.c` — SRU data/clock routing.
- `cp100fx_audio_hw.c` — SPORT, DMA, ISR, sample packing.
- `cp100fx_audio.c` — обработка samples.
- `cp100fx_protocol.c`, `cp100fx_spi_slave.c` — штатный SPI protocol path.
- `sharc-cces/README.md` — CCES project/build configuration.

## Правила

- Сверять физические назначения с документацией конкретной платы; не переносить DEV_BOARD pin map на MONO/STEREO.
- Разделять подтверждённые исходником факты, расчётные значения и аппаратные результаты владельца.
- Не заявлять сборку/тест/измерение без фактического выполнения.
- При изменениях синхронизировать документацию обоих репозиториев и сохранять совместимость общего STM32↔SHARC контракта.
- Группировать связанные изменения в осмысленные коммиты.
