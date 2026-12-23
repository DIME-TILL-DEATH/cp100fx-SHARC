# cp100fx-SHARC

Прошивка ADSP-21489 для CP100FX. Проект CrossCore Embedded Studio находится в [sharc-cces/](sharc-cces/).

**Архитектура:** STM32F405 управляет устройством, ADSP-21489 обрабатывает аудио, AK4621 выполняет стерео ADC/DAC. Базовый аудиотракт DEV_BOARD PN_EB_V1A (AK4621 ADC → SHARC SPORT/DMA → AK4621 DAC) подтверждён владельцем: звук слышен на выходе наушников.

Начало работы:
1. [docs/AGENTS.md](docs/AGENTS.md) — инженерные принципы и карта проекта.
2. [Handoff.md](Handoff.md) — постоянный контекст архитектуры и текущего состояния.
3. [ROADMAP.md](ROADMAP.md) — этапы дальнейшего развития.
4. [docs/README.md](docs/README.md) — индекс технической документации.

Аппаратная база:
- [DEV_BOARD PN_EB_V1A pinout](docs/board-pinout.md)
- [Electrical and firmware guide](docs/sharc-electrical-and-firmware-guide.md)
- [STM32 ↔ SHARC protocol](docs/sharc-dsp.md)

Связанный репозиторий: [DIME-TILL-DEATH/pangaea_cp100fx](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx).
