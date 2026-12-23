# A2-Full: SHARC implementation plan

## Target model signature

A2-Full is the 8-channel form of the A2 WaveNet architecture. It is not created by truncating an A2-Lite model or by changing a runtime flag. The converter detects the model's architecture and exact tensor shapes, then emits the matching kernel layout.

The supported signature shares the 23-layer topology with A2-Lite:
- 23 causal dilated convolution layers; channels and bottleneck = 8;
- kernels: 14 × 6, 2 × 15, 7 × 6;
- dilations: `1,3,7,17,41,101,239` repeated twice, then `1,13`, then the same seven-value sequence;
- LeakyReLU slope 0.01, residual 1×1 transform and input mixin per layer;
- 8 → 1 head rechannel with 16 taps, bias and trailing scale;
- no unsupported gating/FiLM/condition DSP/grouped-convolution options.

The converter rejects models outside this exact supported signature. Detection comes from parsed NAM metadata/tensor shapes, not filename or UI label.

## Reference implementation status

The independent portable reference in `sharc-cces/source/nam/nam_a2_ref.c` supports both 3 and 8 channels. The 8-channel path is a correctness baseline, not the optimized kernel.

A first scalar streaming backend is implemented in `nam_a2_scalar.c/.h`. It packs Core-order weights once into `[tap][input][output]` convolution, `[input][output]` residual and `[tap][channel]` head layouts. Its block API accepts up to 32 frames and keeps per-layer ring state across calls. The tap cursor advances by dilation with one conditional wrap (no modulo in the MAC loop). A host regression compares both Lite and Full against the reference over 2,500 frames in 32-frame calls, which wraps every ring; reset and rerun are covered. The test requires a non-trivial output level and a peak-relative tolerance: with a near-silent fixture an absolute tolerance lets broken kernels pass. Results on the target are in [Scalar backend on ADSP-21489](#scalar-backend-on-adsp-21489).

| Property | A2-Lite | A2-Full |
|---|---:|---:|
| Channels | 3 | 8 |
| Float weights | 1,871 | 12,146 |
| Weight bytes | 7,484 | 48,584 |
| Minimum ring-state floats | 19,110 | 50,960 |
| Minimum ring-state bytes | 76,440 | 203,840 |

The local verification report confirms bit-exact output from the portable reference against the pinned generic Core implementation for 12 models (synthetic and extracted real Lite/Full submodels), seven signal classes and block sizes 1, 32, 64 and mixed. The reference output was invariant to block boundaries; reset matched a fresh instance. These results validate the current math reference, not an optimized SHARC kernel.

The first local target link test found that a single 50,960-word A2-Full history object does not fit the largest internal block (49,152 words). The API now provides nam_a2_ref_init_segments(), which binds 23 independent layer rings and a separate head ring. The contiguous initializer remains for host tests and A2-Lite.

## A2-Full segmented history

For 8 channels, the layer-ring segment sizes are counts of 32-bit SHARC words (one float per word). The 16-tap head ring is a separate 128-word segment.

| Layer | Ring columns | Segment words |
|---:|---:|---:|
| 0 | 6 | 48 |
| 1 | 16 | 128 |
| 2 | 36 | 288 |
| 3 | 86 | 688 |
| 4 | 206 | 1,648 |
| 5 | 506 | 4,048 |
| 6 | 1,196 | 9,568 |
| 7 | 6 | 48 |
| 8 | 16 | 128 |
| 9 | 36 | 288 |
| 10 | 86 | 688 |
| 11 | 206 | 1,648 |
| 12 | 506 | 4,048 |
| 13 | 1,196 | 9,568 |
| 14 | 15 | 120 |
| 15 | 183 | 1,464 |
| 16 | 6 | 48 |
| 17 | 16 | 128 |
| 18 | 36 | 288 |
| 19 | 86 | 688 |
| 20 | 206 | 1,648 |
| 21 | 506 | 4,048 |
| 22 | 1,196 | 9,568 |
| Head | 16 | 128 |
| **Total** | **6,370** | **50,960** |

No individual segment exceeds 9,568 words. The new segmented initializer validates every pointer and exact segment length and resets each ring independently. The linker must place these segments into suitable internal DM blocks/sections.

### Verified placement (CCES 2.12.1, cc21k 8.16.1.0, project `app.ldf`)

Separate arrays alone are not sufficient: with the N2 buffer, weights and all rings defined in one translation unit, the link fails with li1040 (76,486 words not mapped). Splitting the rings into four translation units links:

| Bank | Layers | Words | Block in the test link |
|---|---|---:|---|
| A | 0–6 | 16,416 | block 1 |
| B | 7–13 | 16,416 | block 3 |
| C | 16–22 | 16,416 | block 2 |
| D | 14, 15, head | 1,712 | block 1 |

This layout was linked together with the current application objects (Debug and Release), a 12,156-word N2 receive buffer, 12,146 weights and the 240-word state. About 30,000 words remain across blocks 1–3 beyond the 2,048-word minimum stack and heap reservations. The linker chose the blocks; nothing pins them. Bank C lands in block 2 (the PM block), which matters for later dual-access scheduling.

A separate test program with the same banks and project LDF ran in the ADSP-21489 cycle-accurate simulator: `nam_a2_blob_load_words` plus segmented history matched the host reference exactly (256 samples of one real model, whole block and 32-sample blocks). 256 samples do not wrap the longest rings on target; wraparound is covered on the host.

Not covered: buffers or code added by the optimized kernel (mirrored rings, packed weights, scratch), hardware execution, and the SPI transfer.

The unoptimised portable reference took about 60,000 simulated cycles/sample for A2-Full (`-O`) and 20,700 for A2-Lite, against a raw budget of 9,216. These figures only show that an optimized kernel is mandatory; they are not a NAM performance result.

## Scalar backend on ADSP-21489

Verified with CCES 2.12.1 (cc21k 8.16.1.0). The project includes `nam_a2_scalar.c` through the `source` root; Debug and Release build with 0 errors and 0 warnings. The application does not call NAM, and Release link elimination drops the NAM code from the project DXE.

Cycle-accurate simulator, one real A2-Full model, separate test program with the project LDF, 32-sample blocks, `__builtin_emuclk()` around each block call:

| Build | Frames | Reference cycles/sample | Scalar cycles/sample | Scalar cycles/block | Difference from reference |
|---|---:|---:|---:|---:|---|
| Release (`-O -Ov100`) | 2,560 | 60,156 | 52,933 | 1,693,883 (max 1,693,898) | none (bit-exact) |
| Debug (`-g`) | 128 | 470,144 | 401,052 | 12,833,668 (max 12,833,860) | none (bit-exact) |

The budget at 450 MHz and 48,828 Hz is 9,216 cycles/sample (294,912 per block). The Release scalar kernel is 5.7 times over it, so it is a correctness baseline only. A2-Full has 12,146 weights, most of them one MAC per sample; even with both processing elements the arithmetic alone is likely to use about two thirds of the budget (estimate, not measured).

Code size in Release (`seg_swco`): scalar 3,426 bytes, reference 3,428 bytes, loader 1,420 bytes; the scalar backend also uses reference size helpers. It has no static scratch: per-call scratch is small stack arrays.

### Memory with packed weights

Link test with the application objects, NAM code, 23 rings in four translation units, a 12,156-word N2 receive buffer, both state structs and:

| Weight buffers | Application objects first | Ring banks first | Free after minimum stack/heap |
|---|---|---|---:|
| receive + source + packed (3 copies) | li1040, one 16,416-word bank does not fit | links | about 18,000 words |
| receive + source, packed reusing the receive buffer | links | links | about 30,000 words |

Three copies therefore depend on link order; do not rely on it without explicit LDF placement. Packing into the receive buffer after decoding is a proposal: only its memory footprint was link-tested, not the code. All rings in one translation unit still fail with li1040. The project sources define no NAM ring arrays yet, so the split must be kept when they are added.

## First SIMD convolution microkernel (initial implementation)

The new nam_a2_simd_conv8() function is the first isolated A2-Full SIMD experiment. It computes one 8-output convolution position for either 6 or 15 taps; it does not yet update rings or run a complete layer/model.

- Input history layout: [tap][input channel], 8 contiguous values per tap, oldest tap first, placed in DM.
- Weight layout: [tap][input channel][output channel], with output channel contiguous, placed in PM. Bias is also in PM; output is in DM. The explicit pointer-space qualifiers let CCES use PM and DM buses concurrently rather than treating both read streams as default DM data.
- Adjacent loop iterations access adjacent coefficients and outputs, allowing CCES SIMD_for to map adjacent outputs to PEx/PEy. Keep PM weights/bias and DM history/output 64-bit aligned and confirm their actual internal blocks in the map.
- Accumulation order remains tap-major then input-channel-major for each output, matching the scalar oracle.
- The target source enables SIMD_for; the host regression defines NAM_A2_SIMD_HOST_TEST and runs the same arithmetic as a scalar oracle. Host tests establish indexing and arithmetic only; they do not prove SIMD code generation. CCES SIMD_for is a programmer assertion: all accesses must be suitably aligned, independent across loop iterations and non-aliasing. Keep arrays at least 64-bit aligned and verify actual addresses in the map.
- The local CCES check must inspect generated assembly/listing and confirm PEYEN plus paired data transfers/register use. If the pragma is rejected or the compiler does not vectorize the loop, stop and fix that before extending the kernel.
- This first microkernel is intended for internal SRAM, with the read-only coefficient stream in PM and history/output in DM. Do not put its SIMD operands in external SDRAM. SDRAM experiments concern cold/block-rate data only.
- It is a correctness/measurement probe, not a performance claim. Measure 6-tap and 15-tap cases independently, with arrays in intended memory banks and a scalar reference call for comparison.

The microkernel is deliberately not wired into the scalar streaming backend yet. Integration waits for CCES assembly inspection, cycle measurements and bank-placement validation.

## Kernel strategy

Use A2-Full as the first optimized SHARC target: eight channels naturally form four SIMD pairs. Implement an independent ADSP-21489 kernel; do not copy hx-stomp-nam C or assembly.

1. **Output-channel pairs:** calculate two output channels per SIMD operation; arrange paired coefficients for contiguous PM/DM reads.
2. **Two processing elements:** schedule independent channel pairs across both PEs; balance streams and avoid dependencies between pair calculations.
3. **Memory-bank placement:** distribute input history, weights and state so dual data accesses can use distinct banks. Validate addresses against the linker map.
4. **Tap/channel loop order:** compare tap-major and pair-major layouts. Avoid address arithmetic and modulo in the innermost MAC loop.
5. **Residual path:** fuse bias, 1×1 transform and residual add where it reduces loads/stores without unacceptable numerical drift.
6. **History:** compare DAG circular addressing with power-of-two mirrored history. Measure on ADSP-21489.

Four channel pairs (0/1, 2/3, 4/5, 6/7) are an initial scheduling hypothesis, not a fixed PE mapping.

## N2 loader ABI note

ADSP-21489 uses 32-bit addressable words in the current CCES target configuration (CHAR_BIT=32; sizeof(uint8_t) is unavailable). The N2 target loader therefore accepts uint32_t word arrays and word counts. The host .n2 file remains a little-endian octet stream. The SPI receiver must assemble each four-octet group into the same numeric 32-bit word before calling the loader. No STM32/SHARC SPI protocol change is included here.

## Benchmark protocol

Record cycles/sample and cycles/block; min/mean/max and high-percentile block cycles; deadline utilization/headroom; code size and internal memory footprint; numerical error; sensitivity to input and history wrap.

At 450 MHz and DEV_BOARD sample rate 48,828.125 Hz:
- 9,216 core cycles/sample;
- 294,912 cycles per 32-frame block;
- 589,824 cycles per 64-frame block.

These are raw budgets. DMA ISR, sample unpack/pack, gain and other DSP consume part of them.

## CCES simulator and hardware measurement

Use the ADSP-21489 Cycle Accurate Simulator for functional debugging and instruction/cycle estimates with hot code/data in internal memory. Do not single-step the measured region; avoid printf, breakpoints and host I/O inside it.

On hardware, use the SHARC EMUCLK counter around a whole kernel invocation or block. Keep counters/result storage internal. Run enough iterations to characterize variability, and separately measure the complete audio callback under DMA load. Use the CCES-supported cycle-count facility or documented EMUCLK registers for the installed CCES/processor headers.

The simulator is not a substitute for hardware measurement: memory/peripheral contention, interrupt timing, DMA interaction and exact board clocking can change results. Hardware worst-case deadline margin is the acceptance criterion.

## Memory tiers: internal SRAM and external SDRAM

The board has external MT48LC16M16 SDRAM in addition to the ADSP-21489's 5-Mbit internal SRAM. Treat these as different latency tiers, not interchangeable capacity.

- Internal SRAM is the default for inference code, packed weights read per sample, recurrent layer/head histories, hot scratch, audio DMA buffers and callback state.
- External SDRAM is a candidate for cold or low-frequency objects: model staging/receive copies, inactive model payload, metadata, diagnostics, parameter snapshots and tables fetched once per audio block.
- Do not place per-sample weights or recurrent histories in SDRAM based only on capacity. A candidate needs verified SDRAM controller initialization, linker placement, access latency under DMA load, and deterministic worst-case timing.
- SIMD microkernel operands stay internal for the initial experiment. ADSP-214xx supports SIMD access to external memory in some cases, but the first kernel must not rely on that before the exact access constraints and cycle cost are measured.
- Avoid holding receive + source + packed copies of the full weights in internal SRAM. The next loader/layout experiment should compare decoding directly into final packed layout, safe in-place permutation, and staging cold data in SDRAM before final placement.

## Processing block size

The current SPORT/DMA path uses 32 frames. Keep it for the first A2-Full baseline. At 48,828.125 Hz, 32 frames are about 0.655 ms, 48 frames about 0.983 ms and 64 frames about 1.311 ms. After stable 32-frame inference, compare 48 as the primary larger-block candidate: it remains just under 1 ms and may amortize per-call overhead. Confirm SPORT/DMA descriptor and buffer support before changing the audio path. 64 frames remain an optional latency/performance experiment and exceed 1 ms. Larger blocks do not reduce MAC work per sample; they increase buffering and time before a completed block is delivered.

## References

- [NeuralAmpModelerCore](https://github.com/sdatkinson/NeuralAmpModelerCore) — model schema and numerical reference.
- [nocaseguy/hx-stomp-nam](https://github.com/nocaseguy/hx-stomp-nam) — published 8-channel SHARC optimization approach and measurements. Reference ideas only; no source copied.
