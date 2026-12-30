# Handoff — feature/full-sdram

Цель: квалификация всех 32 МиБ SDRAM и диагностика через STM32. Ветка от dev; парная STM32 feature/full-sdram. SDRAM config для DEV_BOARD, Debug/Release не изменены. См. [memory](docs/nam/production-memory.md) и [SPI](docs/spi-control.md).

Следующий шаг: host CI, CCES SDRAM build/MAP, маркировка D4, холодный JTAG и SPI boot, SYS.MEMORY и замер времени; MONO квалифицировать отдельно. Не включать production и не переносить горячий DSP в SDRAM до стенда.
