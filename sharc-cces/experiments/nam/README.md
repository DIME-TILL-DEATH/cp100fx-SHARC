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

## Full-pipeline target harness (owner PASS)

The idle Release map has confirmed both hot reservations, MODEL and
scratch alignment. The layout is unchanged; only the previously empty
Block 2 remainder now also contains fixture and ABI-save input sections.

From the repository root, generate the deterministic fixture once before
building the isolated project:

```powershell
py -3 sharc-cces/experiments/nam/generate_pipeline_fixture.py
```

The generated header is ignored by Git. It uses the actual existing
`nam_a2_full_pack.py::place/encode_image` to produce a full N2P1 image
with 25 load segments and 25 ring descriptors. The separate chronological
Core-order oracle generates 1280 expected outputs and snapshots of all 184
layer activations every 32 frames; it does not use HX ring permutations or
paired coefficients. No real model file or third-party Python package is
needed. The C loader validates N2P1 header/CRC, bounds, exact topology,
descriptors, bank separation and non-overlap before writing any hot data.
It poisons all rings before reset so zeroing is actually tested.

The separate CCES wrapper uses asm_sprt.h leaf entry/exit around hardware
CALL/RTS, preserving the raw kernel's primary data/DAG registers and MODE1.
It runs with interrupts masked; this is a non-reentrant isolated simulator
bridge, not the production audio ABI. The original kernel loops remain
unchanged.

Build only Release of nam_a2_full_pipeline and run it in ADSP-21489 Cycle
Accurate Simulator. Enable PrimIO console output as in prior target tests.
The debugger result is `g_nam_a2_full_pipeline_results`.

- build_id=0x46554c31, magic=0x4e414d46 when finished;
- status=2 / stage=6 means complete pass; status=3 means failure;
- stage 1 loader, 2 reset, 3 long run at 32 frames, 4 reset again,
  5 replay in 1+7+24-frame calls, 6 done;
- codes 101..108 loader validation, 20 MODE1, 31..33 reset,
  40 output, 41 activation (zero-based layer/channel);
- cycles are raw 32-frame call min/avg/max including ABI bridge and
  EMUCLK read overhead, no reset, load, comparisons or printf;
- numerical tolerance 2e-5*(1+abs(expected)); 1280 frames exceed the
  largest 1196-column ring length. Each pass checks every output and all
  layer activations at every block boundary.

The owner run passed; see the result below. Retain the already generated
Release map for this harness because the fixture and wrapper add sections.
Do not rerun the idle probe or closed tests. Production memory fit remains
unverified.

### First harness build follow-up

Owner compiled main.c and assembled the ABI bridge without errors. The C loader failed on the identifier `bank` (cc0018); it is now renamed to `nam_hot_pool_id`. Rebuild Release incrementally; fixture generation is not needed again. The two ea2547 and two ea1121 assembler warnings remain recorded; the bridge uses internal RAM and no ASM changes were made. Link and simulator validation subsequently passed (see below).

## Full A2-Full pipeline target PASS (25.12.2026)

Owner-run dedicated Release DXE in ADSP-21489 Cycle Accurate Simulator, branch including `841d616`:

```text
NAM A2 full-pipeline target test
magic=0x4e414d46 build_id=0x46554c31 status=2 stage=6 checks=17444
failure_code=0 frame=1256 layer=0 channel=0 expected=0 actual=0 max_error=1.19209289e-07
MODE1 before=0x01011800 after=0x01011800
blocks=40 cycles/block min=263084 avg=263084 max=263099
cycles/sample min=8221 avg=8221 max=8222 (32-frame call, wrapper included)
A2 full-pipeline target test: PASS
```

The isolated full 23-layer/8-channel continuous HX-style kernel, N2P1 fixture
load, ring reset, independent chronological oracle output/activation parity,
1280-frame long-wrap, reset/replay with 1+7+24-frame calls and MODE1 checks
passed. Total 2560 processed frames, 17444 checks. Max absolute error
1.19209289e-7. The measured 32-frame calls include the ABI bridge; no model
loading, reset, comparison or console output is included in the cycle count.

Raw budget: 9216 cycles/sample = 294912 cycles/32-frame block. Worst measured
block 263099 leaves 31813 cycles/block (994.15625 cycles/sample, 10.79%).
Average 263084/32 = 8221.375 cycles/sample, approximately 0.95% above the
reported HX reference 8144 cycles/sample on ADSP-21469. This comparison is
indicative across different processors/measurement conditions, not a
controlled benchmark. These are isolated simulator measurements with a
synthetic model and interrupts masked by the test bridge; not a production
audio callback deadline guarantee, physical-board measurement or validation
of arbitrary trained models.

Close the isolated full-pipeline numerical and cycle test gates. Do not
repeat fixture generation, old kernels, idle probe or this target test
without a relevant code change or a concrete failure. The passing harness Release map has been received and verified (see below). Next work is production
memory planning, interrupt/ABI policy and N2P1 model-loading integration,
including STM32 compatibility, then end-to-end audio-path deadline
validation. Keep the existing audio block size and SPORT/DMA/SRU unchanged.
Production memory fit and real-time deadline remain open; PR #5 stays draft.

## Passing full-pipeline Release map (25.12.2026)

Owner supplied `nam_a2_full_pipeline.map(2).xml` for the successful
build_id=0x46554c31 run. Actual linker allocation:

| Region | Address range | Word width | Used/reserved | Free |
| --- | --- | --- | ---: | ---: |
| NAM code | 0x8C200..0x8C7FF | 48 | 549 | 987 |
| Block 0 SW code | 0x125800..0x13BFFF | 16 | 11130 | 81030 |
| NAM pool 1 | 0xB2000..0xB9FFF | 32 | 32768 | 0 |
| Block 1 data/stack | 0xBA000..0xBBFFF | 32 | 8192 | 0 |
| Block 1 heap | 0xBC000..0xBDFFF | 32 | 8192 | 0 |
| Scratch | 0xC0000..0xC00FF | 32 | 198 | 58 |
| MODEL | 0xC0100..0xC03B7 | 32 | 696 | 0 |
| Block 2 remainder | 0xC03B8..0xC7FFF | 32 | 22611 | 9205 |
| NAM pool 3 | 0xE0000..0xE7FFF | 32 | 32768 | 0 |

Original kernel 187 NW words, ABI bridge 362 NW words. X=0xC0004,
AL=0xC000C remain even. N2P1 image 12639 words at 0xC03B8;
input 1280 at 0xC3518, expected output 1280 at 0xC3A18,
expected activations 7360 at 0xC3F18, ABI save 51 at 0xC5BD8.
Fixture/ABI section is 22610 words plus one alignment word in the region.
Stack bounds 0xBA478..0xBBFFE (ldf_stack_length=7046 words);
heap bounds 0xBC000..0xBDFFE (ldf_heap_length=8190 words). These are
reserved bounds, not measured high-water usage. Both external regions
are unused. Hot pools are reserved in full, not filled to capacity;
actual fixed topology uses 30218 and 32586 words respectively.

Removing 9920 words of test input/oracle data while retaining an
N2P1-sized staging buffer releases 38.75 KiB, yielding nominal
19125 words (74.71 KiB) in Block 2 remainder before new runtime
allocations and alignment. The passing map closes the isolated harness
memory gate; it does not establish production memory fit, ISR safety,
DMA bank contention or real-time deadline. No source or LDF change.
Next: inspect actual production SHARC LDF/runtime and corresponding STM32
model transport; plan reservations, staging, IRQ/ABI and integration.
Do not rerun this test or request this map again absent relevant changes.
