# NAM sources for ADSP-21489

- nam_a2_ref.c/.h: independent Core-order Lite/Full reference and segmented history oracle.
- nam_a2_scalar.c/.h: scalar baseline for future Lite/reference, not real-time Full.
- nam_a2_blob.c/.h, tools/nam_a2_convert.py: N2 v1 strict converter/loader; explicit --variant lite|full for SlimmableContainer.
- tools/nam_a2_full_pack.py: [canonical N2P1 packing](../../../docs/nam/a2-full-n2p1-format.md).
- [pipeline](pipeline/README.md): folded ASM/ABI, validated loader, test-only baseline/scheduled, optional baked audio. [Current audio and telemetry](../../../docs/nam/audio-isr.md), [ABI](../../../docs/nam/trained-abi.md).

Host tests: `mingw32-make -C sharc-cces/tests/nam test` from repo root. [Core](https://github.com/sdatkinson/NeuralAmpModelerCore), [HX](https://github.com/nocaseguy/hx-stomp-nam), [GPL notices](../../../THIRD_PARTY_NOTICES.md).
