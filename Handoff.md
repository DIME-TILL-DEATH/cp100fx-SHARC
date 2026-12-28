# HANDOFF — CP100FX SHARC

Ветка `dev`: этап DSP module framework, парного запуска и управления STM32 интегрирован. 28.12.2026 владелец подтвердил работу этапа DEV_BOARD после исправления первого SPI handshake. Подробности и границы приёмки — [SPI v1](docs/spi-control-v1.md), [запуск](docs/sharc-dsp.md), [ROADMAP](ROADMAP.md).

Парный STM32: [dev](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/tree/dev). Независимая [библиотека эффектов](sharc-cces/effect-library/README.md) сохранена вне CCES и DSP Framework. Новая задача не назначена; не начинать интеграцию эффектов без решения владельца.
