# CP100FX SHARC — CCES

CCES 2.12.1, project cp100fx_sharc, ADSP-21489. Import Existing Project в sharc-cces; Debug/Release/SDRAM use [memory.ldf](memory.ldf). Board selector в source/config.h, default DEV_BOARD. [Pinout](../docs/board-pinout.md), [READY and SPI](../docs/sharc-dsp.md), [MAP/SDRAM](../docs/nam/production-memory.md).

[Стенд управления](../docs/spi-control-v1.md) — DSP_SPI_CONTROL=1 в C Compiler и на STM32. После переноса файлов и переименования LDF сделать Refresh, Clean и Build.

Обычные конфигурации запускают gain-only, folded linked. Baked NAM: generate local header `python sharc-cces/tests/nam/prepare_audio.py path/to/NAMs.zip` from repository root; set CP100FX_NAM_AUDIO_TEST=1 in Release C Compiler only, clean/build, use Release DXE. Remove flag afterwards. [Listening and telemetry](../docs/nam/audio-isr.md). Comparison profile separate: [trained-abi](../docs/nam/trained-abi.md).

Host regressions from root: `mingw32-make -C sharc-cces/tests/nam test`, `mingw32-make -C sharc-cces/tests/nam sanitize-ubsan` (GNU Make, sh, GCC, Python 3). Retain reference, converter/packer, memory, comparison and audio performance tests. [Sources](source/nam/README.md), [GPL notices](../THIRD_PARTY_NOTICES.md). Host tests do not validate target timing.
