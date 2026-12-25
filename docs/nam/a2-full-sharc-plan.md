# A2-Full — validated SHARC pipeline and integration plan

**25 Dec 2026: isolated correctness, cycle and memory gates PASS.** Production audio integration, SRAM fit and on-board deadline remain open. Complete earlier evidence and reproducible target harness at [pre-cleanup snapshot](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/tree/b01bc07e191fd6696a3228c5e411615795f15c47).

For the 400 MHz DEV_BOARD measurements and current Release configuration see [profile-400.md](profile-400.md). The simulator figures below use a 450 MHz budget.

## Architecture

8 channels, 23 layers: kernels 14×6, 2×15, 7×6; dilations [1,3,7,17,41,101,239] twice, [1,13], then [1,3,7,17,41,101,239]. 16-tap head, LeakyReLU slope 0.01, 12146 Core-order float32 weights. [A2 math](a2-lite-math-mapping.md). Portable reference covers 3/8 channels and was compared with pinned NeuralAmpModelerCore 0.7.0 / `98e6836298529c130241c3a54fc990a2c841f3ec`; Full reference segmented histories 50960 words, not one object larger than largest 49152-word bank. Scalar traversal-order baseline retained for Lite/reference, not Full real-time fallback.

GPL-3.0-only adaptation of [HX ASM](https://github.com/nocaseguy/hx-stomp-nam/blob/main/src/sharc/nam_a2_simd.asm) and [packer](https://github.com/nocaseguy/hx-stomp-nam/blob/main/tools/sharc/nam_pack.py). Two PEs of one SHARC core calculate adjacent outputs. Ring columns L=(K−1)d+1, write step S=(K−1)(d−1)+1; dilated taps read consecutively by circular DAG. Each layer's weights/history in opposite physical banks, scratch third bank. Continuous K*8 MAC per pair, fused residual-to-next-ring write, head activation sum and 16-tap head. Do not reintroduce per-tap calls/gathers.

## Sources and build boundary

[ASM](../../sharc-cces/source/nam/pipeline/nam_a2_full_pipeline.asm), [ABI](../../sharc-cces/source/nam/pipeline/nam_pipeline_abi.asm), [loader](../../sharc-cces/source/nam/pipeline/nam_pipeline_loader.c), [application LDF](../../sharc-cces/cp100fx.ldf), [packer](../../sharc-cces/source/nam/tools/nam_a2_full_pack.py), [N2P1](a2-full-n2p1-format.md). Debug and SDRAM retain the original kernel. Release includes the original kernel and the new test schedule with the same ABI. [Application layout and checks](production-memory.md). Caller must reset after load. Test bridge non-reentrant, masks interrupts, assumes scalar primary-register C entry.

## Owner-run validation

CCES 2.12.1 Release, ADSP-21489 Cycle Accurate Simulator, source including `841d616`:

```text
NAM A2 full-pipeline target test
magic=0x4e414d46 build_id=0x46554c31 status=2 stage=6 checks=17444
failure_code=0 frame=1256 layer=0 channel=0 expected=0 actual=0 max_error=1.19209289e-07
MODE1 before=0x01011800 after=0x01011800
blocks=40 cycles/block min=263084 avg=263084 max=263099
cycles/sample min=8221 avg=8221 max=8222 (32-frame call, wrapper included)
A2 full-pipeline target test: PASS
```

17444 checks: fixture load, poison→reset, 1280 samples in 40×32-frame calls, all 184 activations at every block boundary, reset and replay in 1+7+24 calls. Longest 1196-column ring crossed. Independent chronological Core-order oracle; synthetic model, not arbitrary trained-model proof. Absolute error ~float32 epsilon. Timing includes ABI bridge but excludes load/reset/verification/console. Interrupts masked; no DMA/audio contention.

| Measure | Result |
| --- | ---: |
| Avg block cycles | 263084 |
| Worst observed block | 263099 |
| Budget (450 MHz / 48828.125 Hz, 32 frames) | 294912 |
| Worst observed spare | 31813 (10.79%) |
| Avg exact cycles/sample | 8221.375 |
| Worst block / 32 | 8221.84375 |
| HX ADSP-21469 reported reference | 8144 cycles/sample |

HX difference +0.95%, indicative across different processors/conditions. [PASS commit](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/commit/84d6aab87df4ce4ecc4e345b2d480af933244413).

## Verified placement — passing Release map

Owner `nam_a2_full_pipeline.map(2).xml` ([record](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/commit/b01bc07e191fd6696a3228c5e411615795f15c47)); word widths differ, do not add unlike words. Both pools NO_INIT, loaded/reset at runtime; external regions unused.

| Region | Inclusive address range | Word bits | Used/reserved | Free |
| --- | --- | ---: | ---: | ---: |
| IVT | 0x8C000..0x8C0A7 | 48 | 168 | 0 |
| Other NW | 0x8C0A8..0x8C0FF | 48 | 1 | 87 |
| NAM code | 0x8C200..0x8C7FF | 48 | 549 | 987 |
| Block 0 SW | 0x125800..0x13BFFF | 16 | 11130 | 81030 |
| Block 1 pool | 0xB2000..0xB9FFF | 32 | 32768 | 0 |
| Block 1 stack/data | 0xBA000..0xBBFFF | 32 | 8192 | 0 |
| Block 1 heap | 0xBC000..0xBDFFF | 32 | 8192 | 0 |
| Block 2 scratch | 0xC0000..0xC00FF | 32 | 198 | 58 |
| Block 2 MODEL | 0xC0100..0xC03B7 | 32 | 696 | 0 |
| Block 2 remainder | 0xC03B8..0xC7FFF | 32 | 22611 | 9205 |
| Block 3 pool | 0xE0000..0xE7FFF | 32 | 32768 | 0 |

- 187 NW kernel + 362 NW ABI words. Pools actual 30218/32586 words (2550/182 spare); 62804 used across pools. Histories 50832 + terminal 8 + head 128 =50968. MODEL header/table 568 + head 128=696. Total hot pools required + MODEL 63500 words (248.05 KiB), before scratch/ABI/code. Spare inside fully reserved pools is not freely allocatable.
- Scratch 198 words, X=0xC0004, AL=0xC000C even, retained `_NAM_N[2]` pad. ABI save 51 words.
- Fixture image at 0xC03B8 12639 words; input 1280 at 0xC3518; expected 1280 at 0xC3A18; activations 7360 at 0xC3F18; ABI save at 0xC5BD8 (51 words). 22610 data + 1 align word. Remove 9920 input/oracle words → 38.75 KiB freed; retaining same-sized staging nominal 19125 words / 74.71 KiB available in Block2 remainder before new runtime allocation/alignment.
- Stack 0xBA478..0xBBFFE length 7046, heap 0xBC000..0xBDFFE length 8190; reserved bounds not high-water. No production DMA in test; application fit still open.

## Closed approaches

Reference and scalar correct, scalar Full 52933 cycles/sample; C-layer projection 26753 excluding head/callback; rejected ring-SIMD 1482/3508 per conv call vs full C-layer 1075/2089 per sample (not identical work). Retired SIMD/streaming-layer code, standalone harnesses and runner. No re-testing absent concrete reason; [history](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/tree/b01bc07e191fd6696a3228c5e411615795f15c47). Preserve reference/scalar for future Lite.

## Production integration gates

1. [Application memory layout](production-memory.md) implemented in source. Pending clean CCES builds, DXE symbol checks, actual MAP review and on-board SDRAM qualification. Confirm the fitted part and MS0 wiring before the standalone SDRAM test.
2. Review IRQ/ABI ownership and interrupt dispatch. The isolated bridge masks interrupts, assumes scalar primary-register C entry and is non-reentrant. Do not mask an entire audio block blindly.
3. Coordinate STM32 transport and word order; validate host topology and complete target image before writing hot memory. Load/reset/activate outside callback, no concurrent mutation; safe bypass/failure handling.
4. Verify integrated Release map and trained-model parity; measure complete 32-frame callback with ISR/DMA contention in simulator and on DEV_BOARD, no underrun/overrun and measured headroom. Production integration is a separate milestone; isolated PASS does not close the production gates.
