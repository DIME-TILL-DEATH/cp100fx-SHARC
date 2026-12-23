# NAM sources for ADSP-21489

All target/reference NAM source files for the SHARC project live here. CCES includes this directory through the existing `source` source root.

- `nam_a2_ref.c/.h` — independent portable A2 reference for 3-channel A2-Lite and 8-channel A2-Full.
- Optimized A2-Full kernel and model converter will be added here.

Host smoke tests live in `sharc-cces/tests/nam/` and are built separately. The reference is not yet validated against Core golden vectors and is not the optimized target kernel.

References: [NeuralAmpModelerCore](https://github.com/sdatkinson/NeuralAmpModelerCore), [nocaseguy/hx-stomp-nam](https://github.com/nocaseguy/hx-stomp-nam). We use published algorithmic ideas and performance measurements only; no C or assembler source is copied.
