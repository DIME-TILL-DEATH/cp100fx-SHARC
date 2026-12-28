# cp100fx-SHARC

Прошивка ADSP-21489 для CP100FX. [CCES project](sharc-cces/), STM32F405 управляет устройством, SHARC выполняет real-time DSP, AK4621 — стерео ADC/DAC. DEV_BOARD PN_EB_V1A подтверждена на плате.

**[Холодный старт DEV_BOARD и MONO](docs/sharc-dsp.md)** с STM32 `dev`. STM32 однократно выдаёт `Pangaea_CP100FX_NAM_DEV.ldr` для DEV_BOARD или `Pangaea_CP100FX_NAM_MONO.ldr` для MONO, затем проверяет [SPI](docs/spi-control-v1.md) и запускает кодек. Стартовый MASTER/EXPRESSION 127/127. Для отладки можно заменить DXE через CCES без сброса STM32. Образ готовит владелец под конкретную плату. 28.12.2026 владелец подтвердил успешный этап DEV_BOARD после исправления SPI-handshake. Подробные измерения, проверка MONO и смены профилей под нагрузкой остаются в программе приёмки. Независимая [библиотека эффектов](sharc-cces/effect-library/README.md) сохраняется вне проекта CCES.

**NAM A2-Full folded работает в реальном аудиотракте при 400 МГц.** Владелец подтвердил хороший звук Peavey 5150 Full, горячий перезапуск, 1125746 блоков без измеренных нарушений deadline/DMA/MODE1. Консервативный максимум 230444/262144 тактов на 32 кадра (87,91%, 12,09% измеренного резерва), без библиотечного dispatcher. [Аудиотест и постоянная телеметрия](docs/nam/audio-isr.md), [проверенная MAP](docs/nam/production-memory.md), [сравнение и ABI](docs/nam/trained-abi.md).

Обычная сборка стартует без профиля. Выбор в /NAM на STM32 запускает [загрузку N2P1 по SPI](docs/spi-control-v1.md) и [смену модели](docs/control-architecture.md). Тест с запечённой моделью доступен по CP100FX_NAM_AUDIO_TEST=1. Folded остаётся штатным ядром Full. Динамическая смена подтверждена пока только на хосте.

Базовая идея HX NAM от [nocaseguy](https://github.com/nocaseguy/hx-stomp-nam); [GPL notices](THIRD_PARTY_NOTICES.md).

[AGENTS.md](AGENTS.md) · [Handoff.md](Handoff.md) · [ROADMAP.md](ROADMAP.md) · [Документация](docs/README.md) · [STM32 repo](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx)
