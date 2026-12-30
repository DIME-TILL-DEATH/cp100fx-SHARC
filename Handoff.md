# Handoff — feature/full-sdram

DEV_BOARD full-range SDRAM test passed in CCES (owner report 31.12.2026). Owner deferred separate STM32 SPI boot test. Normal CCES Debug/Release now enable full startup qualification only on DEV_BOARD, with internal fallback flag. Cold pool implemented; NAM reservation and existing SRAM FX pool unchanged. See [memory](docs/nam/production-memory.md).

Isolated GCC/UBSan full-driver + pool mock tests passed for both DEV_BOARD configurations; full checkout unavailable. Next: CCES Clean Build/MAP and verify report/pool stats, then integrate future effect consumers separately with ISR retirement and measured external-memory CPU cost. Integrated boot/telemetry, D4 marking, duration, audio/NAM and MONO qualification still pending. No new SPI protocol; paired STM32 branch already has startup report and extended DEV_BOARD timeout.
