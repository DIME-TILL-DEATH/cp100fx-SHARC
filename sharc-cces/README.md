# CP100FX SHARC — CCES

CCES 2.12.1, project cp100fx_sharc, ADSP-21489. Import Existing Project в sharc-cces; Debug/Release/SDRAM/TestBench use [memory.ldf](memory.ldf). Board selector в source/config.h, default DEV_BOARD. [Pinout](../docs/board-pinout.md), [READY and SPI](../docs/sharc-dsp.md), [MAP/SDRAM](../docs/nam/production-memory.md).

[Запуск](../docs/sharc-dsp.md) и [обмен](../docs/spi-control-v1.md) встроены в обычную сборку. Для звука требуется парная STM32. Удалить старые локальные флаги standalone и SPI, сделать Refresh, Clean и Build. Сборка SDRAM использует CP100FX_SDRAM_TEST=1 и CP100FX_SDRAM_FULL_TEST=1, проверяет все 32 МиБ до DMA и формирует SPI LDR. Debug/Release на DEV_BOARD штатно выполняют полный тест и включают внешний пул; MONO/STEREO сохраняют внутренний staging. CP100FX_USE_EXTERNAL_SDRAM=0 возвращает внутренний staging в обычной DEV_BOARD сборке. Профилирование без аудио держит READY высоким.

Обычные конфигурации запускают gain-only, folded linked. Baked NAM: generate local header `python tools/prepare_audio.py path/to/NAMs.zip` from repository root; set CP100FX_NAM_AUDIO_TEST=1 in Release C Compiler only, clean/build, use Release DXE. Remove flag afterwards. [Listening and telemetry](../docs/nam/audio-isr.md). Comparison profile separate: [trained-abi](../docs/nam/trained-abi.md).

Host regressions from root: `mingw32-make -C sharc-cces/tests/nam test`, `mingw32-make -C sharc-cces/tests/nam sanitize-ubsan` (GNU Make, sh, GCC, Python 3). Retain reference, converter/packer, memory, comparison and audio performance tests. [Sources](source/modules/nam/README.md), [GPL notices](../THIRD_PARTY_NOTICES.md). Host utilities: [tools/](../tools/README.md). Host tests do not validate target timing.

**DSP TestBench:** choose the checked-in `TestBench` configuration, Clean/Build, load `TestBench/cp100fx_sharc_bench.dxe` standalone. No macro edits, no LDR output. Normal Debug/Release unchanged. See [run and report export](../docs/dsp-testbench.md). CLASSIC-only Preamp and Power Amp are native source modules but excluded from current target builds; do not optimize them.

CCES source roots are strictly `source` and `system` in all configurations. A local `effect-library`, venv or other project-root directory is not a target source. If stale generated makefiles still mention it, remove only the generated build directory and rebuild; no Python include paths needed.
