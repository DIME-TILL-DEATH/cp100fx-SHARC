# CP100FX SHARC — CCES

CCES 2.12.1, project `cp100fx_sharc`, ADSP-21489. Import Existing Project at sharc-cces; Debug, Release and SDRAM use [cp100fx.ldf](cp100fx.ldf). See [memory map and qualification](../docs/nam/production-memory.md) before running SDRAM, which destructively tests MS0 through JTAG. DEV_BOARD PN_EB_V1A audio confirmed, master/expression gain (not bit-exact bypass). `source/cp100fx_config.h`: exactly one MONO_MODEL, STEREO_MODEL, DEV_BOARD (default); legacy mappings not mixed. [Pinout](../docs/board-pinout.md).

## NAM

A2-Full 8ch/23 layers, isolated CCES 2.12.1 Release ADSP-21489 Cycle Accurate Simulator PASS: 17444 checks, max abs error 1.19209289e-7, 8221 cycles/sample average, rounded maximum 8222, worst observed spare 31813 cycles/32-frame block (10.79%). Isolated SRAM map verified. Synthetic model and masked interrupts; production SRAM, IRQ/DMA and board deadline remain open. [A2-Full](../docs/nam/a2-full-sharc-plan.md), [sources](source/nam/README.md), [N2P1](../docs/nam/a2-full-n2p1-format.md), [N2 v1](../docs/nam/a2-binary-format-v1.md). `source/nam/pipeline/` linked in all configurations. Internal staging by default, external in SDRAM. No active audio/SPI NAM integration. Review production layout/interrupts before enabling; preserve 32 frames and SPORT/DMA/SRU. [GPL notices](../THIRD_PARTY_NOTICES.md).

## Regression checks on relevant changes

From repository root:

```powershell
mingw32-make -C sharc-cces/tests/nam test
mingw32-make -C sharc-cces/tests/nam sanitize-ubsan
```

GNU Make, sh on PATH and Python 3. Old standalone projects, runner, and microkernel/streaming-layer harness retired; [pinned history](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/tree/b01bc07e191fd6696a3228c5e411615795f15c47) available for concrete reproduction needs. No repeat of closed tests; cleanup is not new Release validation.
