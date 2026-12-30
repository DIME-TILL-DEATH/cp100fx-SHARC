# NAM module for ADSP-21489

- nam.c/.h: runtime lifecycle and descriptor; nam_update.c/.h: exclusive model installation.
- [pipeline](pipeline/README.md): folded ASM/ABI, validated N2P1 loader, test-only comparison and optional baked model.
- [fixtures](fixtures/README.md): locally generated test headers, not required for normal builds.
- [reference](reference/README.md): C oracle, scalar Lite/Full baseline and older N2 v1 reader. Excluded from all CCES configurations; compiled only by host tests.
- [tools](../../../../tools/README.md): host conversion, packing and local fixture generation, outside the CCES project.
- [Audio and telemetry](../../../../docs/nam/audio-isr.md), [ABI](../../../../docs/nam/trained-abi.md), [GPL notices](../../../../THIRD_PARTY_NOTICES.md).

Host tests: `make -C sharc-cces/tests/nam test` from repository root (mingw32-make on Windows).
