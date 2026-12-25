# NAM sources for ADSP-21489

- `nam_a2_ref.c/.h`: independent portable reference (Lite 3ch, Full 8ch), contiguous/segmented history; previously validated against pinned Core, host and target simulator.
- `nam_a2_scalar.c/.h`: traversal-order baseline for future Lite/reference comparisons; Full measured 52933 cycles/sample, not selected Full path.
- `nam_a2_blob.c/.h`, `tools/nam_a2_convert.py`: allocation-free N2 v1 Core-order numeric-word loader and strict converter (standalone WaveNet, explicit --variant lite|full for SlimmableContainer).
- `tools/nam_a2_full_pack.py`: N2P1 Full prepacking. [Format](../../../docs/nam/a2-full-n2p1-format.md).
- `pipeline/`: continuous ASM, ABI and N2P1 loader linked in [application configurations](../../../docs/nam/production-memory.md). Inference pending IRQ review.

A2-Full 8ch/23 layers, isolated CCES 2.12.1 Release ADSP-21489 Cycle Accurate Simulator PASS: 17444 checks, max abs error 1.19209289e-7, 8221 cycles/sample average, rounded maximum 8222, worst observed spare 31813 cycles/32-frame block (10.79%). Isolated SRAM map verified. Synthetic model and masked interrupts; production SRAM, IRQ/DMA and board deadline remain open. [Verified target results](../../../docs/nam/a2-full-sharc-plan.md). Test-only poison/reset checker removed; caller resets after load. ABI masks interrupts, non-reentrant; no audio/SPI integration yet. Historical validated sources [snapshot](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/tree/b01bc07e191fd6696a3228c5e411615795f15c47).

Regression tests: `mingw32-make -C sharc-cces/tests/nam test` from repository root; `sanitize-ubsan` as needed. GNU Make, sh and Python 3. Retired SIMD/stream-layer targets removed. [Core](https://github.com/sdatkinson/NeuralAmpModelerCore), [HX](https://github.com/nocaseguy/hx-stomp-nam) GPL-3.0-only [notices](../../../THIRD_PARTY_NOTICES.md).

Current selection: folded only in normal builds; baseline/scheduled remain in opt-in comparison profile. [Trained target PASS and integration policy](../../../docs/nam/trained-abi.md). Normal loader prepares folded before mandatory reset. Audio dispatch remains pending.
