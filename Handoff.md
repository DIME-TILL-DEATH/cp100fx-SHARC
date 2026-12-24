# HANDOFF — CP100FX SHARC

> **25.12.2026 — FULL A2-FULL PIPELINE TARGET PASS; isolated memory gate closed.** Next: production SRAM layout, IRQ/ABI, N2P1 loading/STM32 compatibility and audio-path deadline. No repeated work on closed tests or discarded SIMD kernels. Validated isolated pipeline is the baseline for production integration on dev; PR #5 covers the kernel milestone.

## Репозитории и правила

[cp100fx-SHARC](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC), kernel milestone branch `feature/nam-a2-full-streaming`, [PR #5](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/pull/5), integration base dev. [STM32 pangaea_cp100fx](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx). Shared protocol changes coordinated in both repos. [AGENTS.md](AGENTS.md), [ROADMAP.md](ROADMAP.md), [docs](docs/README.md). Owner runs CCES/target; do not claim new validation or repeat tests without touched code/concrete fault.

## Аппаратная база

DEV_BOARD PN_EB_V1A audio confirmed. CLKIN 25 MHz; MCLK DAI_P08, BICK DAI_P06, LRCK DAI_P09; ADC SDTO DAI_P10 → SPORT3 RX/DMA, SPORT0 TX/DMA → DAI_P20 DAC SDTI; jumper XP2-43 ↔ XP2-30. Standalone master/expression gain, not bit-exact bypass. MONO/STEREO retain legacy mapping and STM32-controlled boot. [Pinout](docs/board-pinout.md), [protocol](docs/sharc-dsp.md). Keep SPORT/DMA/SRU and 32-frame block.

## Подтверждённый результат

```text
NAM A2 full-pipeline target test
magic=0x4e414d46 build_id=0x46554c31 status=2 stage=6 checks=17444
failure_code=0 frame=1256 layer=0 channel=0 expected=0 actual=0 max_error=1.19209289e-07
MODE1 before=0x01011800 after=0x01011800
blocks=40 cycles/block min=263084 avg=263084 max=263099
cycles/sample min=8221 avg=8221 max=8222 (32-frame call, wrapper included)
A2 full-pipeline target test: PASS
```

1280 samples + 1280 replay, independent chronological Core-order oracle, outputs and all 184 layer activations at block boundaries, long-wrap, reset, MODE1 preserved. Raw budget 294912 cycles/block, worst observed spare 31813 (10.79%). HX ADSP-21469 reference 8144 cycles/sample, indicative only. Synthetic model, masked IRQ. Not physical-board NAM or production deadline proof.

map(2): 187 NW kernel + 362 NW ABI words; 198 scratch, 696 MODEL, both hot pools 32768 words reserved, topology uses 30218/32586. X=0xC0004, AL=0xC000C. N2P1 12639 words / 50556 octets. Block 2 remainder used 22611 incl fixture and ABI, free 9205. External memory unused. [Full results](docs/nam/a2-full-sharc-plan.md), [PASS commit](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/commit/84d6aab87df4ce4ecc4e345b2d480af933244413), [map commit](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/commit/b01bc07e191fd6696a3228c5e411615795f15c47).

## Исходники после cleanup

`sharc-cces/source/nam/pipeline/`: continuous ASM (instructions unchanged), exact ABI, loader minus test-only ring poison/check, reference LDF minus fixture section. Excluded in Debug/Release; production LDF unchanged. Mandatory reset after load. Packer retained, [N2P1 format](docs/nam/a2-full-n2p1-format.md); N2 v1 converter/blob/reference/scalar retained for reference and Lite; host regression Makefile retained minus obsolete targets. Removed isolated projects/harnesses, fixture generator, runner, failed ring-SIMD and dependent microkernel/streaming-layer experiments. All original evidence and sources in [pinned pre-cleanup history](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/tree/b01bc07e191fd6696a3228c5e411615795f15c47). Cleanup is not a new target build or run.

## Следующие задачи

1. Inspect production application LDF, map, DMA, stack/heap and state; transplant verified hot reservations, allocate non-overlapping N2P1 staging (12639 words for fixed image) and ABI save. No test fixture or duplicate reference weights/history in production.
2. Review IRQ/ABI ownership and interrupt dispatch. The isolated bridge masks interrupts, assumes scalar primary-register C entry and is non-reentrant. Do not mask an entire audio block blindly.
3. Coordinate STM32 transport and word order; validate host topology and complete target image before writing hot memory. Load/reset/activate outside callback, no concurrent mutation; safe bypass/failure handling.
4. Verify integrated Release map and trained-model parity; measure complete 32-frame callback with ISR/DMA contention in simulator and on DEV_BOARD, no underrun/overrun and measured headroom. Production integration is a separate milestone; isolated PASS does not close the production gates.
