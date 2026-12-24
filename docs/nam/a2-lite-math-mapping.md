# A2-Lite: math mapping and implementation constraints

## Pinned upstream reference

- Repository: [sdatkinson/NeuralAmpModelerCore](https://github.com/sdatkinson/NeuralAmpModelerCore)
- Inspected revision: `98e6836298529c130241c3a54fc990a2c841f3ec` (Core 0.7.0, main at inspection time).
- A2 specialized implementation: `NAM/standard/a2/model.cpp`, `NAM/standard/a2/model.h`.
- Generic WaveNet implementation: `NAM/wavenet/model.cpp`, `NAM/wavenet/detail.h`, `NAM/wavenet/params.h`.
- Numerical cross-check: `tools/test/test_a2_fast.cpp`, which compares the specialized A2 path with generic WaveNet for identical configuration and weights.
- SHARC performance reference: [nocaseguy/hx-stomp-nam](https://github.com/nocaseguy/hx-stomp-nam), especially `src/dsp/nam_a2.c`, `tools/nam2c.py`, `tools/sharc/nam_pack.py`, and the SHARC SIMD implementation. These files are studied, not copied.

Pinning the exact Core revision is essential: A2 shape detection and fast-path implementation evolve independently of the older reference used by hx-stomp-nam.

## A2-Lite shape signature

The fast path is deliberately narrow. Accept only a WaveNet configuration with all of these invariants:

- one layer array containing exactly 23 layers;
- input size = condition size = output size = 1;
- channels = bottleneck = 3 (A2-Lite);
- kernel sizes: 14 layers of 6, then 2 layers of 15, then 7 layers of 6;
- dilations: `1,3,7,17,41,101,239` repeated twice, then `1,13`, then the same seven-value sequence;
- LeakyReLU with negative slope 0.01 on all layers;
- no gating, secondary activation, FiLM, condition DSP, grouped convolution or post-stack head;
- active layer 1x1 residual convolution, one group;
- head rechannel: 3 → 1, kernel size 16, bias enabled;
- head scale is the final weight in the weight stream (the Core fast path reads it from the stream).

Do not silently approximate a configuration that differs from this signature. The host converter must reject unsupported models with a precise diagnostic.

## Computation graph

For each input sample (u[n]):

1. **Rechannel:** (x_i = r_i u[n]), for 3 channels.
2. For each of 23 layers:
   - write the current 3-channel vector (x) into this layer's dilated history;
   - compute 3 output channels with a causal 1-D convolution (kernel size (K_l), dilation (d_l)) plus convolution bias;
   - add input mixin (m_i u[n]);
   - apply LeakyReLU: (a_i = z_i) if (z_i ge 0), otherwise (0.01 z_i);
   - accumulate activated channels into the global head accumulator;
   - except after the final layer, apply biased 1×1 transform and residual-add it into (x).
3. Store the accumulated 3-channel activation in the 16-tap head history.
4. Apply the 16-tap rechannel convolution, add head bias, multiply by head scale, emit one output sample.

For a layer with kernel (K) and dilation (d), the minimum causal history length is ((K-1)d+1) columns. Tap order is oldest to newest; the newest tap multiplies the current sample. The implementation must preserve this ordering.

## Weight stream contract

The upstream generic WaveNet and Core A2 fast path agree on this logical stream:

1. rechannel weights: 3;
2. for each layer, in order:
   - convolution weights: (3 	imes 3 	imes K_l), serialized with output channel, input channel, then tap as the nested logical order;
   - convolution bias: 3;
   - input mixin weights: 3;
   - layer1x1 weights: (3 	imes 3);
   - layer1x1 bias: 3;
3. head weights: (3 	imes 16);
4. head bias: 1;
5. trailing head scale: 1.

A2-Lite has **1,871 float weights = 7,484 bytes**. A2-Full has 12,146 float weights = 48,584 bytes. These counts are structural checks, not proof that a model has the supported A2 configuration.

The Core fast path transforms convolution storage into tap-major, column-major channel matrices to expose contiguous channel operations. The older hx-stomp-nam C reference indexes the same logical stream directly. Both represent the same math, but their floating-point accumulation order and memory layout differ. Our portable C reference should be simple and explicit; the converter will generate the target kernel layout only after host equivalence is established.

## Eigen replacement boundary

The A2-Lite reference needs only a small set of operations; it does not need an Eigen clone:

- scalar multiply/add and dot/MAC;
- 3×3 matrix-vector transform for each convolution tap;
- 3×3 matrix-vector transform for residual 1×1;
- leaky-ReLU;
- fixed-size circular history reads/writes;
- 3-channel accumulation and 16-tap head dot product.

Keep dimensions and strides explicit. Do not introduce heap allocation in the processing function. The portable reference may use straightforward loops; the target kernel may use different layouts and instruction scheduling.

## Memory sizing

The exact minimum ring storage (no power-of-two expansion or mirrored tail) is:

- sum of 23 layer history lengths: 6,354 columns;
- plus 16 head columns;
- A2-Lite (3 channels): 19,110 floats = 76,440 bytes;
- A2-Full (8 channels): 50,960 floats = 203,840 bytes.

This is only the mathematical minimum for per-sample ring histories. Block-oriented mirrored rings, scratch buffers, alignment, DMA buffers, code placement and memory-bank constraints add overhead. Core's default fast path uses power-of-two rings with a mirrored tail for block processing; that is an optimization candidate, not an automatic choice for our SHARC layout.

The local ADSP-21489 project-LDF link test showed that the A2-Full 50,960-word history cannot be placed as one object: the largest internal block is 49,152 words. A2-Full therefore uses a segmented API: 23 independent layer rings plus a separate 128-word head ring. The largest individual layer ring is 9,568 words. The reference layout has since been linked together with the current application and run in the simulator; see [a2-full-sharc-plan.md](a2-full-sharc-plan.md#verified-placement--passing-release-map). The optimized Full pipeline has subsequently passed its isolated Release map and simulator gates; production fit remains open.

A2-Full weights are 12,146 words and fit as a standalone object in the project LDF. A2-Full history totals 50,960 words. Do not infer that weights + history fit simply because their aggregate is below nominal 5 Mbit SRAM; the physical memory is divided into blocks with different PM/DM capabilities and reserved runtime regions.

## SHARC optimization questions to measure

### A2-Lite (3 channels)

The published hx-stomp-nam SIMD layout requires an even channel count and rejects 3 channels. Its 8-channel A2-Full kernel therefore does **not** solve A2-Lite SIMD packing for us.

Research these alternatives independently:

- SIMD pair for channels 0/1 plus scalar channel 2;
- one PE computes channel 0 while the other computes channels 1/2 with a different schedule;
- vectorize across independent frames rather than channels, as Core's A2-Lite fast path does for NEON;
- scalar unrolled 3×3 kernel as the baseline.

Compare cycles/sample, memory traffic, code size and numerical error. Do not assume that channel-pair SIMD is faster on SHARC without measuring the generated instructions and hardware cycles.

### A2-Full (8 channels)

The 8-channel continuous HX-style paired-output pipeline is adapted and validated on ADSP-21489: 8221 cycles/sample in isolated Release simulator. See [A2-Full result](a2-full-sharc-plan.md). Full uses an even-channel schedule; do not repeat discarded SIMD experiments or assume this kernel supports Lite.

### Ring buffers and block size

Compare:
- exact-length circular rings using SHARC DAG circular addressing;
- power-of-two rings with mirrored tails for contiguous block reads;
- block size equal to the existing audio DMA half-buffer (currently 32 frames).

The reference kernel may use a different block strategy if it wins on measured worst-case cycles and memory use. No runtime modulo/division or ring-copy spikes should be accepted without profiling.

## Validation sequence

1. Build host A2-Lite reference and validate deterministic weights/input against pinned Core 0.7.0.
2. Compare max absolute error, RMS error and ESR; include silence, impulse, constant, sine, noise and boundary/wraparound tests.
3. Validate converter weight count, offsets, architecture signature, CRC and malformed/truncated files.
4. Compare scalar SHARC kernel with host reference.
5. Compare SIMD candidate(s) with scalar kernel and host reference.
6. Measure hardware cycles/sample and worst-case 32-frame block time on ADSP-21489.
7. Only then integrate inference into the existing audio callback.

Never use simulated instruction count as a substitute for measured hardware cycles.
