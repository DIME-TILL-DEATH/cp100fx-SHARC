# cp100fx-SHARC

Прошивка ADSP-21489 для CP100FX. [CCES project](sharc-cces/), STM32F405 управляет устройством, SHARC выполняет real-time DSP, AK4621 — стерео ADC/DAC. DEV_BOARD PN_EB_V1A подтверждена на плате.

**[Первый двунаправленный SPI-транспорт](docs/spi-control-v1.md)** доступен на DEV_BOARD с DSP_SPI_CONTROL=1 с обеих сторон. По умолчанию независимый режим CCES. Аппаратные тесты обмена предстоят.

**NAM A2-Full folded работает в реальном аудиотракте при 400 МГц.** Владелец подтвердил хороший звук Peavey 5150 Full, горячий перезапуск, 1125746 блоков без измеренных нарушений deadline/DMA/MODE1. Консервативный максимум 230444/262144 тактов на 32 кадра (87,91%, 12,09% измеренного резерва), без библиотечного dispatcher. [Аудиотест и постоянная телеметрия](docs/nam/audio-isr.md), [проверенная MAP](docs/nam/production-memory.md), [сравнение и ABI](docs/nam/trained-abi.md).

Обычные Debug/Release/SDRAM не требуют локальных весов и запускают gain-only до реализации динамической активации; тест с запечённой моделью доступен по CP100FX_NAM_AUDIO_TEST=1. Folded — единственный штатный Full kernel, baseline/scheduled только в сравнительном профиле. Динамическая передача моделей STM32 ещё не реализована.

Базовая идея HX NAM от [nocaseguy](https://github.com/nocaseguy/hx-stomp-nam); [GPL notices](THIRD_PARTY_NOTICES.md).

[AGENTS.md](AGENTS.md) · [Handoff.md](Handoff.md) · [ROADMAP.md](ROADMAP.md) · [Документация](docs/README.md) · [STM32 repo](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx)
