# NAM sources for ADSP-21489

All target/reference NAM source files for the SHARC project live here. CCES includes this directory through the existing source source root.

- nam_a2_ref.c/.h — independent portable A2 reference for 3-channel A2-Lite and 8-channel A2-Full. Includes both contiguous and segmented history initialization.
- nam_a2_scalar.c/.h — scalar streaming backend with one-time Core-order to traversal-order weight packing, segmented history and a maximum 32-frame block API. It matches the reference on the host (Lite/Full, 2,500 samples) and in the ADSP-21489 simulator (real A2-Full model), but is far over the real-time budget; it has not run on hardware.
- nam_a2_blob.c/.h — allocation-free N2 v1 validation/decoder using uint32_t word pointers and word counts. This matches the ADSP-21489 32-bit addressable-word model; do not reintroduce uint8_t or byte-pointer parsing.
- tools/nam_a2_convert.py — host-only converter for standalone A2 WaveNet and SlimmableContainer; the latter requires --variant lite|full.

Host tests live in sharc-cces/tests/nam/ and can be run on Windows with:
~~~powershell
mingw32-make -C sharc-cces/tests/nam clean test
mingw32-make -C sharc-cces/tests/nam sanitize-ubsan
~~~

The recipes need `sh` on PATH (for example from Git for Windows). On Windows the UBSan target traps on undefined behaviour because MinGW ships no sanitizer runtime.

The reference and word loader pass the host tests, match the pinned NeuralAmpModelerCore generic WaveNet (local harness), build with CCES 2.12.1 and match the host output in the ADSP-21489 simulator. The reference is not an optimized target kernel and has not run on hardware. For A2-Full placement rules see [a2-full-sharc-plan.md](../../../docs/nam/a2-full-sharc-plan.md).

N2 v1 keeps the Core float32 weight order. The scalar backend uses a separate packed buffer (same float count, plus the source weights while packing); see the [linker-map results](../../../docs/nam/a2-full-sharc-plan.md#memory-with-packed-weights) for this extra 12,146-word A2-Full buffer. SIMD-specific packing is the next step.

References: [NeuralAmpModelerCore](https://github.com/sdatkinson/NeuralAmpModelerCore), [nocaseguy/hx-stomp-nam](https://github.com/nocaseguy/hx-stomp-nam). We use published algorithmic ideas and performance measurements only; no C or assembler source is copied.

- `nam_a2_simd.c/.h` — isolated scalar/SIMD layout experiments. The explicit one-pair assembly candidate `nam_a2_simd_pair_asm_conv2()` is not yet validated on CCES/ADSP-21489; use `sharc-cces/tests/nam/target/nam_a2_simd_pair_asm_bench.c` as its standalone simulator harness.
