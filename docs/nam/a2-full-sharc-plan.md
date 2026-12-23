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

| Property | A2-Lite | A2-Full |
|---|---:|---:|
| Channels | 3 | 8 |
| Float weights | 1,871 | 12,146 |
| Weight bytes | 7,484 | 48,584 |
| Minimum ring-state floats | 19,110 | 50,960 |
| Minimum ring-state bytes | 76,440 | 203,840 |

Synthetic identity-path smoke tests cover both channel counts. They do not replace Core golden-vector comparison.

## Kernel strategy

Use A2-Full as the first optimized SHARC target: eight channels naturally form four SIMD pairs. Implement an independent ADSP-21489 kernel; do not copy hx-stomp-nam C or assembly.

1. **Output-channel pairs:** calculate two output channels per SIMD operation; arrange paired coefficients for contiguous PM/DM reads.
2. **Two processing elements:** schedule independent channel pairs across both PEs; balance streams and avoid dependencies between pair calculations.
3. **Memory-bank placement:** distribute input history, weights and state so dual data accesses can use distinct banks. Validate addresses against the linker map.
4. **Tap/channel loop order:** compare tap-major and pair-major layouts. Avoid address arithmetic and modulo in the innermost MAC loop.
5. **Residual path:** fuse bias, 1×1 transform and residual add where it reduces loads/stores without unacceptable numerical drift.
6. **History:** compare DAG circular addressing with power-of-two mirrored history. Measure on ADSP-21489.

Four channel pairs (0/1, 2/3, 4/5, 6/7) are an initial scheduling hypothesis, not a fixed PE mapping.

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

## Processing block size

The current SPORT/DMA path uses 32 frames. Keep it for the first A2-Full baseline. At 48,828.125 Hz, 32 frames are about 0.655 ms and 64 frames about 1.311 ms. A 64-frame block may reduce per-call overhead and improve block-vectorized scheduling, but does not reduce MAC work per sample. It doubles buffering and time before a completed block is delivered. Test 64 only after stable 32-frame inference. If 1 ms is a strict maximum, 64 frames exceed it; 48 frames are about 0.983 ms, subject to DMA/SPORT support.

## References

- [NeuralAmpModelerCore](https://github.com/sdatkinson/NeuralAmpModelerCore) — model schema and numerical reference.
- [nocaseguy/hx-stomp-nam](https://github.com/nocaseguy/hx-stomp-nam) — published 8-channel SHARC optimization approach and measurements. Reference ideas only; no source copied.
