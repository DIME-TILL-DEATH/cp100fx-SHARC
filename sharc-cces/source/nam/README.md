# NAM sources for ADSP-21489

All target/reference NAM source files for the SHARC project live here. CCES includes this directory through the existing source source root.

- nam_a2_ref.c/.h — independent portable A2 reference for 3-channel A2-Lite and 8-channel A2-Full.
- nam_a2_blob.c/.h — allocation-free N2 v1 header/CRC validation and float32 decode.
- tools/nam_a2_convert.py — host-only strict NAM JSON converter; Python standard library only.

Host tests live in sharc-cces/tests/nam/ and are built separately. The reference is not yet validated against Core golden vectors and is not the optimized target kernel. N2 v1 preserves Core weight order; final A2-Full SIMD-specific weight packing remains a later kernel-layout task.

References: [NeuralAmpModelerCore](https://github.com/sdatkinson/NeuralAmpModelerCore), [nocaseguy/hx-stomp-nam](https://github.com/nocaseguy/hx-stomp-nam). We use published algorithmic ideas and performance measurements only; no C or assembler source is copied.
