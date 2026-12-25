# CP100FX — Roadmap

> [Audio ISR / baked NAM](docs/nam/audio-isr.md): feature/nam-audio-isr from dev e4edee4. Release bench opt-in baked Peavey 5150 Full (local ignored fixture, CRC E9506891), mono selected ADC to dual mono DAC. Folded loader, prewarm before DMA; permanent C-handler instrumentation and coherent foreground snapshot/reset. Target build/MAP/sound/deadline pending. Normal configs without test flag remain gain-only; no STM32 protocol change.

> Folded is the sole normal-build A2-Full path; nam_pipeline_load() prepares it automatically, then caller resets before processing. Baseline/scheduled are comparative-profile only. Baked standalone audio dispatch now implemented on feature/nam-audio-isr; production model transport pending. Keep one nonnested audio ISR, polling elsewhere; noncritical LED timer may be delayed/dropped. See [policy](docs/nam/trained-abi.md#accepted-integration-policy-and-merge-boundary).

> [Trained A2-Full / IRQ ABI](docs/nam/trained-abi.md): owner confirmed isolated target PASS v3 at bbee023 (672 blocks, CRC D21B657F, folded max 227805 cycles, error vs baseline 6.14673e-8, no MODE1 failures). Folded selected for normal builds; baseline/scheduled profile-only. Test flags removed. Practical ISR/deadline validation pending; normal audio unchanged.
> [A2-Full 400 MHz](docs/nam/profile-400.md) — DEV_BOARD profile v2 passed on 37a7268. Worst observed spare before DMA was 10.83% for scheduled and 13.10% for folded, with bit-identical synthetic outputs. Base dev Release starts gain-only; the current bench branch enables the local listening fixture in Release. Only the opt-in NAM profile stops before DMA. Trained folded v3 has passed; next measure the complete callback after IRQ/ABI review. The previous x2 experiment is closed.

## Current baseline (25.12.2026)

- DEV_BOARD PN_EB_V1A audible ADC → SPORT3 RX/DMA → SHARC → SPORT0 TX/DMA → DAC confirmed at Audio_poth_work (27d1f26). SDRAM audio recovered after STM32 reset. Paired firmware test pending.
- Common A2-Lite/Full C reference, N2 v1 converter and word loader validated on host and target simulator. Scalar baseline retained for future Lite/reference, not Full real-time path.
- A2-Full 8ch/23 layers, isolated CCES 2.12.1 Release ADSP-21489 Cycle Accurate Simulator PASS: 17444 checks, max abs error 1.19209289e-7, 8221 cycles/sample average, rounded maximum 8222, worst observed spare 31813 cycles/32-frame block (10.79%). Isolated SRAM map verified. Synthetic model and masked interrupts; production SRAM, IRQ/DMA and board deadline remain open. [Details](docs/nam/a2-full-sharc-plan.md).
- N2P1 host packer/isolated loader validated with synthetic Full fixture; production transport and audio integration pending.
- Retired target projects/runner/fixture and rejected SIMD/layer experiments: [historical snapshot](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/tree/b01bc07e191fd6696a3228c5e411615795f15c47). Do not repeat closed tests.

## Fixed resources

STM32F405 controls device/UI/model transfer, ADSP-21489 real-time DSP, AK4621 stereo ADC/DAC. Internal SRAM 5 Mbit (640 KiB) for hot weights/history/scratch, code and DMA. SDRAM MT48LC16M16 holds cold N2P1 staging and range descriptors in the standalone SDRAM configuration. Production use requires board qualification. One active model, host packing, no runtime allocation/repacking in callback. Preserve SPORT/DMA/SRU and 32 frames. DEV_BOARD budget at 400 MHz / 48828.125 Hz is 8192 cycles/sample or 262144 cycles/block. The earlier simulator result used a 450 MHz budget. Profile v2 leaves 1250 cycles/block for baseline and 34339 for folded before IRQ/DMA.

## Next: production A2-Full integration

1. [Application memory layout](docs/nam/production-memory.md) implemented in source. Owner confirmed Debug build on `0b77312`. Fixed SDRAM cc0020 (undefined `pSDSTAT0`) using ADSP-21489 IOP 0x1803. Owner reported Release and SDRAM builds without errors or warnings. Both XML maps passed symbol checks. SDRAM moves 12789 words out of Block 2, leaving 31232 words in mem_block2_pm32_rest. Direct DXE checks and board qualification pending. DEV_BOARD and STEREO schematics agree on MS0. DEV_BOARD initially returned BUSY (5) before SDRAM setup. D2 confirmed -4B (400 MHz). Check D4 timing grade. Confirmed EPCTL=0xF1 (B0SD set), SDSTAT0=8 on entry. SDCTL/SDRRC preset observed before ___lib_setup_c. Standalone SDRAM now handles the exact DEV_BOARD preset destructively. Owner confirmed first READY (2) on 29ea80e with all 12789 words passing. Repeat READY and 100 MHz SDCLK on R5 confirmed. Resetting STM32 after SHARC started restored audio. Verify [active-low audio READY](docs/sharc-dsp.md) with the matching STM32 dev firmware in both startup orders and after a DXE reload. Keep 7000 cycles/sample as a further optimization target. Measure the integrated audio callback with IRQ/DMA to determine the actual control budget.
2. Use the accepted single audio-ISR ownership: keep the current kernel IRQ mask, scalar primary-register C entry and non-reentrant bridge. Other control tasks poll; optional LED timer may be deferred/dropped. Verify practical ISR context and deadline during integration; no exhaustive nested IRQ work required.
3. Coordinate STM32 transport and word order; validate host topology and complete target image before writing hot memory. Load/reset/activate outside callback, no concurrent mutation; safe bypass/failure handling.
4. Verify integrated Release map and trained-model parity in ISR (isolated trained v3 already passed); measure complete 32-frame callback with ISR/DMA contention in simulator and on DEV_BOARD, no underrun/overrun and measured headroom. Production integration is a separate milestone; isolated PASS does not close the production gates.

## Later

A2-Lite (3 channels, independent pair-plus-tail or scalar schedule against retained reference), A1, further architectures. Multi-preset, hot swap and larger external storage deferred until needed and measured.
