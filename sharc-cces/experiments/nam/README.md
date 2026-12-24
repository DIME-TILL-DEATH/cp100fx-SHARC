# Experimental HX-style A2-Full pipeline

This directory contains the full SHARC assembly pipeline adapted from
[nocaseguy/hx-stomp-nam](https://github.com/nocaseguy/hx-stomp-nam), under
GPL-3.0-only. See the repository-level `LICENSE` and
`THIRD_PARTY_NOTICES.md`.

The assembly retains the reference architecture:

- special dilated ring geometry: `L=(K-1)d+1`, `S=(K-1)(d-1)+1`;
- continuous circular-DAG traversal of `K*8` values per output pair;
- PEx/PEy adjacent-output accumulation with interleaved PM coefficients;
- residual 1x1 output fused into the next layer's ring write;
- per-layer activation accumulation and a 16-tap head.

## Current port boundary

The source currently retains HX fixed addresses:

- scratch: `0xC0000`;
- model header/table: `0xC0100`;
- assembly code: `0x8C200`.

These addresses were selected for the HX ADSP-21469 environment. Matching
address ranges exist in the CP100FX ADSP-21489 map, but the current
`app.ldf` does not yet reserve/map the complete code and DM scratch sections.

The CCES project has a recursive root source entry. Merely placing this file
outside `source` did **not** keep it out of builds: the first owner-run
CCES 2.12.1 build showed that `experiments/` was compiled in both the
application and streaming-layer harness projects.

The root source entry is now explicitly configured to exclude `experiments`
in both Debug and Release. A host regression test checks both configurations.
This keeps this unvalidated pipeline out of the default application and
streaming-layer DXEs. The assembly remains a porting artifact and is not
currently CCES-buildable: its upstream assembler dialect still needs a
dedicated CCES syntax port, isolated project and ADSP-21489-specific LDF.

Before enabling it:

1. define ADSP-21489-specific code and DM/PM sections in an isolated LDF;
2. verify PM/DM aliases, bank conflicts and every fixed address in the Release map;
3. confirm the CCES assembler accepts the source and inspect generated listing;
4. connect the N2P1 target loader (the current runtime accepts N2 v1 only);
5. run complete 23-layer parity, reset, long-wrap, MODE1 and cycle tests.

No target build, simulator pass or real-time claim is made for this source yet.
