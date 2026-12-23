# NAM sources for ADSP-21489

All target/reference NAM source files for the SHARC project live here. CCES includes this directory through the existing source source root.

- nam_a2_ref.c/.h — independent portable A2 reference for 3-channel A2-Lite and 8-channel A2-Full. Includes both contiguous and segmented history initialization.
- nam_a2_blob.c/.h — allocation-free N2 v1 validation/decoder using uint32_t word pointers and word counts. This matches the ADSP-21489 32-bit addressable-word model; do not reintroduce uint8_t or byte-pointer parsing.
- tools/nam_a2_convert.py — host-only converter for standalone A2 WaveNet and SlimmableContainer; the latter requires --variant lite|full.

Host tests live in sharc-cces/tests/nam/ and can be run on Windows with:
~~~powershell
mingw32-make -C sharc-cces/tests/nam clean test CC=gcc PYTHON=python
mingw32-make -C sharc-cces/tests/nam sanitize-ubsan CC=gcc PYTHON=python
~~~

The portable reference has been compared with the pinned NeuralAmpModelerCore generic WaveNet implementation by the owner-provided local harness. The new word-oriented loader and segmented-history changes still require a fresh host test run and CCES 2.12.1 build. The reference is not an optimized target kernel. A2-Full linker placement across internal memory sections remains to be verified.

N2 v1 keeps the Core float32 weight order; final A2-Full SIMD-specific packing is deferred until the kernel layout and PE/memory-bank schedule are measured.

References: [NeuralAmpModelerCore](https://github.com/sdatkinson/NeuralAmpModelerCore), [nocaseguy/hx-stomp-nam](https://github.com/nocaseguy/hx-stomp-nam). We use published algorithmic ideas and performance measurements only; no C or assembler source is copied.
