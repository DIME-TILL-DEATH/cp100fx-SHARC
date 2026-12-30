# Handoff — feature/full-sdram

Цель: квалификация всех 32 МиБ SDRAM и диагностика через STM32. Ветка от dev; парная STM32 feature/full-sdram. SDRAM config для DEV_BOARD, Debug/Release не изменены.

31.12.2026 владелец подтвердил полный тест через CCES на DEV_BOARD: status=2, tested_words=8388608, SDCLK расчётные 100 MHz. Полный отчёт: [memory](docs/nam/production-memory.md#dev_board-full-range-cces-test-2026-12-31).

Следующий шаг: холодный SPI boot нового LDR и SYS.MEMORY через STM32, замер времени; маркировка D4, MAP, host CI, аудио/NAM и reset paths. MONO отдельно. Не включать production и не переносить горячий DSP в SDRAM до стенда.
