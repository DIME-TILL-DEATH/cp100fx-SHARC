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

## ADSP-21489 memory placement

The dedicated Debug and Release project assembled and linked in the owner-run
CCES 2.12.1 build. The first Release map confirmed 187 NW words of pipeline
code but was only an idle probe: no hot pools were reserved, Block 1 and
Block 3 were consumed by the expandable C stack/heap, and X was at the odd
address 0xC0003. The new layout follows the actual HX
[`place()`](https://github.com/nocaseguy/hx-stomp-nam/blob/main/tools/sharc/nam_pack.py)
and [SIMD ASM](https://github.com/nocaseguy/hx-stomp-nam/blob/main/src/sharc/nam_a2_simd.asm).

| Region | HX ADSP-21469 | CP100FX ADSP-21489 |
| --- | --- | --- |
| Code (48-bit) | 0x8C200 | 0x8C200..0x8C7FF |
| Scratch, Block 2 | 0xC0000 | 0xC0000..0xC00FF |
| MODEL, Block 2 | 0xC0100 | 0xC0100..0xC03B7 |
| Hot pool Block 1 | 0xB2000..0xB9FFF | Same |
| Hot pool Block 3 | 0xE0000..0xE7FFF | Same |
| Block 1 upper 16K | delay | 0xBA000..0xBBFFF stack/general; 0xBC000..0xBDFFF heap/aux |
| Block 2 remainder | — | 0xC03B8..0xC7FFF general PM data / future staging |

The SW16 alias starts at 0x125800 and does not overlap the reserved NW code.
The packer assigns each layer's history and paired weights to opposite hot
banks, with scratch in Block 2. Both complete 32,768-word pools are now
linker-reserved NO_INIT, not initialized or populated by the idle probe.
For the fixed 23-layer A2-Full topology the calculated allocation is:

- Block 1: 30,218 / 32,768 words (2,550 spare).
- Block 3: 32,586 / 32,768 words (182 spare).
- MODEL: 11 header + 5 initial ring descriptor + 23*24 layer-table words =
  568; followed by 128 head-history words, total 696.
- Scratch: count storage is two words to retain the pad; actual X=0xC0004,
  AL=0xC000C, total 198 words (confirmed by the updated Release map).

The upper Block 1 split is specific to the isolated CCES project, not HX
delay allocation and not the production CP100FX memory map. Stack/heap
reserve-expand can consume only their respective 8K runtime ranges. No
N2 receive buffer is allocated at this stage; future staging must not
overlap the hot pools, scratch, or MODEL. The existing N2 v1 runtime does
not consume N2P1 yet.

## Validation boundary

Default application and streaming-layer CCES Debug/Release builds exclude
`experiments/`. The dedicated project remains an idle probe and does not
load model words or call the ASM. The owner supplied an updated Release map
(`nam_a2_full_pipeline.map(1).xml`) confirming this layout: 187 NW code
words, both 32,768-word NO_INIT pools, 696 MODEL words, 198 scratch words,
X=0xC0004, AL=0xC000C, stack 0xBA068..0xBBFFE and heap
0xBC000..0xBDFFE. Block 2 remainder is empty (31,816 words). No external
memory is occupied. The isolated reservation/alignment gate is closed.

1. Connect the N2P1 data supply and full pipeline target harness; inspect
   generated listing, reset, address initialization, numerical parity,
   long-wrap and MODE1 behavior.
2. Measure full pipeline cycles/sample and validate production SRAM and
   deadline separately. No production integration before those gates.

The new isolated Release map confirms linker reservations, not populated
model data, numerical parity, execution or production memory fit.
