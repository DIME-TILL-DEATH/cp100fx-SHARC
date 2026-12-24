# CP100FX — Roadmap

## Current baseline (25.12.2026)

- DEV_BOARD PN_EB_V1A audible ADC → SPORT3 RX/DMA → SHARC → SPORT0 TX/DMA → DAC confirmed on board. No repeat bring-up needed.
- Common A2-Lite/Full C reference, N2 v1 converter and word loader validated on host and target simulator. Scalar baseline retained for future Lite/reference, not Full real-time path.
- A2-Full 8ch/23 layers, isolated CCES 2.12.1 Release ADSP-21489 Cycle Accurate Simulator PASS: 17444 checks, max abs error 1.19209289e-7, 8221 cycles/sample average, rounded maximum 8222, worst observed spare 31813 cycles/32-frame block (10.79%). Isolated SRAM map verified. Synthetic model and masked interrupts; production SRAM, IRQ/DMA and board deadline remain open. [Details](docs/nam/a2-full-sharc-plan.md).
- N2P1 host packer/isolated loader validated with synthetic Full fixture; production transport and audio integration pending.
- Retired target projects/runner/fixture and rejected SIMD/layer experiments: [historical snapshot](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/tree/b01bc07e191fd6696a3228c5e411615795f15c47). Do not repeat closed tests.

## Fixed resources

STM32F405 controls device/UI/model transfer, ADSP-21489 real-time DSP, AK4621 stereo ADC/DAC. Internal SRAM 5 Mbit (640 KiB) for hot weights/history/scratch, code and DMA. SDRAM MT48LC16M16 is potential cold/staging only after wiring/controller/DMA/timing validation. One active model, host packing, no runtime allocation/repacking in callback. Preserve SPORT/DMA/SRU and 32 frames. Raw budget 9216 cycles/sample at 450 MHz / 48828.125 Hz = 294912 cycles/block.

## Next: production A2-Full integration

1. Inspect production application LDF, map, DMA, stack/heap and state; transplant verified hot reservations, allocate non-overlapping N2P1 staging (12639 words for fixed image) and ABI save. No test fixture or duplicate reference weights/history in production.
2. Review IRQ/ABI ownership and interrupt dispatch. The isolated bridge masks interrupts, assumes scalar primary-register C entry and is non-reentrant. Do not mask an entire audio block blindly.
3. Coordinate STM32 transport and word order; validate host topology and complete target image before writing hot memory. Load/reset/activate outside callback, no concurrent mutation; safe bypass/failure handling.
4. Verify integrated Release map and trained-model parity; measure complete 32-frame callback with ISR/DMA contention in simulator and on DEV_BOARD, no underrun/overrun and measured headroom. Production integration is a separate milestone; isolated PASS does not close the production gates.

## Later

A2-Lite (3 channels, independent pair-plus-tail or scalar schedule against retained reference), A1, further architectures. Multi-preset, hot swap and external cold staging deferred until needed and measured.
