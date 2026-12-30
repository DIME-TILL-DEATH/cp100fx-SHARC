# Handoff — feature/full-sdram

DEV_BOARD full-range SDRAM test and empty cold-pool initialization passed in CCES (owner reports 31.12.2026), including PMCTL 0x00C20010 and 0x00D20010 full-test results. Normal Debug/Release enable SDRAM on DEV_BOARD, with internal fallback flag. NAM reservation and existing SRAM FX pool unchanged. See [memory](docs/nam/production-memory.md).

Implementation stage complete; isolated host mock tests passed, full CI pending. Actual MAP and on-target allocations not yet verified. Next: integrate effect consumers separately with ISR retirement and measured external-memory CPU cost. Owner deferred separate SPI boot/telemetry to integrated tests; D4 marking, duration, audio/NAM and MONO qualification pending. Paired STM32 already has startup report and extended DEV_BOARD timeout.
