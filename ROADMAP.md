# CP100FX SHARC — Roadmap

## Реализовано

- DEV_BOARD SPORT3 RX / SPORT0 TX, PCG, AK4621, холодный старт и парный SPI; базовый звук и первый handshake подтверждены владельцем 28.12.2026.
- [A2-Full folded](docs/nam/trained-abi.md), N2P1 runtime loader, warmup/fade, измеритель Audio ISR и согласованные снимки телеметрии. Исторический baked NAM тест: 230444/262144 cycles/block (87,91%), без текущих FX/dispatcher; не WCET. [Измерения](docs/nam/audio-isr.md), [memory](docs/nam/production-memory.md).
- [IR4096/FIRA](docs/ir-fira.md): mono PCM24, двойной банк коэффициентов, проверка CRC, горячая замена с wet-only fade, нормализация энергии, Volume/Pan и диагностируемый latched fault. Общий writer для SPI и RAM.
- [Gate](docs/gate.md) с raw ADC L sidechain и mono gain после NAM, до IR.
- [DSP framework](docs/dsp-module-framework.md): один context-based ops interface, нативные mono/stereo модули, общий bounded SRAM pool, foreground allocation/retirement и ISR acknowledgement. A2-Full: EQ1 → FX1 → NAM → Gate → IR → EQ2 → FX2 → RV (заглушка). Resonance Filter только в FX1.
- [DSP3](docs/spi-control.md): 16 адресуемых слотов, TYPE/ENABLE/local U16, SLOT_STATUS, контейнеры NAM/IR через общий bulk; STM32 runtime model, конфигурации и меню подключены. Владелец подтвердил работу парной схемы на устройстве.
- [Effect library](effect-library/README.md): 2 ещё не интегрированных алгоритма (Delay, Reverb); Cabinet/Presence/Output удалены по решению владельца. EQ, Master EQ, Chorus, Flanger, Phaser, Tremolo, Resonance Filter, Gate, Compressor, Preamp, Power Amp и Early Reflections — нативные модули в `source/modules`; тестовые эталоны вне CCES. Исторический [CI SHARC](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/actions/runs/52629114376) и [CI STM32](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/actions/runs/52729352068) успешны до переноса; не target acceptance.

- [SDRAM DEV_BOARD](docs/nam/production-memory.md): полный стартовый тест 32 МиБ и инициализация внешнего пула 8 375 808 слов подтверждены владельцем через CCES; bounded best-fit manager и SYS.MEMORY реализованы. SRAM FX pool и горячие данные сохранены. Отдельная SPI boot/telemetry проверка отложена до комплексной приёмки.

## Приёмка текущего A2-Full

1. CCES normal Release, baked/comparative build по необходимости; проверить native source entries, MAP (в том числе `tools/check_memory.py --fx-pool`), SRAM sections cp_dma/cp_spi/cp_ir и реальные размеры контекстов. Для DEV_BOARD с SDRAM добавить `--external`; проверить пустой mem_sdram_free в MAP, размещение служебных данных в SRAM, D4 speed grade, длительность стартового теста и реальное выделение буферов при интеграции эффектов. MONO квалифицировать отдельно.
2. Собрать LDR DEV_BOARD/MONO, квалифицировать холодный старт, повторное подключение при CCES reload, обрыв SPI в каждой фазе, повторную загрузку и восстановление скаляров. Проверить на обеих платах; версия LDR должна совпадать с DSP3.
3. [DSP TestBench](docs/dsp-testbench.md): готовая конфигурация CCES TestBench, 65 сценариев mono/stereo FX включая Compressor и Early Reflections, Gate, synthetic NAM A2-Full и paced IR/FIRA; сохранить baseline и сравнивать каждую итерацию. Затем измерить max handler cycles и fault/deadline counters отдельно для NAM, Gate, IR, mono/stereo FX, обоих EQ и комбинаций, включая переходы/замены при SPI-трафике. DEV_BOARD 400 MHz, 48828.125 Hz, 32 frames; номинальная библиотека 48 kHz. Не переносить старые измерения на новый тракт. Целевой резерв ≥10%; при необходимости оптимизировать Full и FX. Раздельно CPU и SRAM admission.
4. IR: h[0]/h[4095], gain/pan, энергия и пики, нормализация, несколько реальных IR, повторный вход браузера. Ранее владелец сообщал DSP error при продолжающемся wet audio; аппаратная причина не подтверждена. Проверить ir_ctx, FIRA latched status и DMA без чтения read-clear FIRDMASTAT; не сбрасывать fault вслепую.
5. Прослушивание, корректность независимых экземпляров, отказ назначения и восстановление параметров при смене типа. Согласовать CPU admission до разрешения неподтверждённых комбинаций. Пиковые метрики, MAP и полный стендовый протокол хранить в профильных docs.

## Следующие этапы

- Завершить ресурсную модель и [preset resource transaction](docs/design/dsp-preset-transaction.md) совместно с [постоянным хранением STM32](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/docs/preset-persistent-storage-design.md). Подготовка объектов в SDRAM, атомарное применение, надёжное восстановление; проектирование, не реализованный ABI.
- CLASSIC и A2LIGHT: отдельные специализированные обработчики; Preamp и Power Amp предназначены исключительно для CLASSIC, оптимизация производительности не требуется по решению владельца, исходная математика сохранена. Их CCES размещение и подключение к графу — этап CLASSIC. Compressor — нативный, включён в TestBench; DSP3/menu mapping отдельным парным изменением. Далее, согласовать состав слотов/меню, безопасное переключение профиля на границе блока. A2-Lite 3ch отдельным schedule; затем исследовать A1. Не реанимировать закрытые ring-SIMD, x2 и microkernel эксперименты.
- Reverb, Delay, остальные эффекты — разработка в независимой библиотеке и отдельная интеграция после измерения памяти/CPU. RV в текущем CCES остаётся заглушкой. Early Reflections перенесён, stereo, два внешних кольца, SRAM metadata; измерение TestBench, подключение к графу и ресурсный admission отдельно. По решению владельца длинные буферы ER, Delay и Reverb (включая Spring) во внешней SDRAM, внутренняя SRAM приоритетно для NAM; измерять пики, переходы и совместный ISR на реальной плате. Delay: общий TIME_MS U16, фиксированные головы/crossfade и согласованный Tap Tempo; хвосты и ресурсный admission отдельно; длинные буферы SDRAM.
- Тюнер и USB: отдельный поток чистого входа, фильтрация/децимация, сохранить audio clocks до согласования физического аудио.
- Парный Console/MIDI/remote API со STM32 и PangaeaApps; внешние schema/IDs проектируются отдельно от внутреннего DSP3.

[STM32 ROADMAP](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/ROADMAP.md) · [Документация](docs/README.md) · [Нереализованные design notes](docs/design/README.md).
