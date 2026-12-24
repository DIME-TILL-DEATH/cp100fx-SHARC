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

These addresses were selected for the HX ADSP-21469 environment. The isolated
ADSP-21489 LDF reserves code at `0x8C200..0x8C7FF` (1,536 48-bit words),
scratch at `0xC0000..0xC00FF` and runtime model metadata/head-ring space at
`0xC0100..0xC02A3` (420 32-bit words). The corresponding SW16 alias of the
reserved code range is excluded from `mem_block0_sw16`; the remaining SW16
region starts at `0x125800`. This is a bounded initial code reservation, not
a verified final memory fit; the Release map must confirm actual usage and
all PM/DM aliases.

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

1. finish resolving any LDF region/alias conflicts and verify all fixed addresses in the Release map;
2. confirm the CCES assembler accepts the source and inspect generated listing;
3. connect the N2P1 target loader (the current runtime accepts N2 v1 only);
4. run complete 23-layer parity, reset, long-wrap, MODE1 and cycle tests.

No target build, simulator pass or real-time claim is made for this source yet.
