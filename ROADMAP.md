# CP100FX — Roadmap

## Current baseline

**DEV_BOARD PN_EB_V1A audio path is operational.** The owner confirmed audible audio at the headphone output after programming STM32 and running SHARC standalone from CCES. The basic AK4621 ADC → ADSP-21489 → AK4621 DAC path is established. Hardware bring-up is not the current workstream.

## Fixed architecture and resources

- STM32F405: device control, UI, peripherals, model transfer.
- ADSP-21489: realtime audio DSP, SPORT3 RX/DMA → processing → SPORT0 TX/DMA.
- AK4621: stereo ADC/DAC.
- Internal ADSP SRAM: 5 Mbit (~640 KiB). Keep latency-critical code/data here: active inference weights, layer histories, hot scratch, audio DMA buffers and frequently accessed state.
- External SDRAM MT48LC16M16 is available on the board and is part of the memory budget, not categorically out of scope. Use it selectively for cold/low-frequency data (for example model-transfer/staging copies, metadata, diagnostics, parameter snapshots or tables read once per block). Do not put per-sample weights, recurrent histories or other hot-path operands there unless measurements prove the access pattern meets the deadline with margin.
- External-memory use depends on confirming SDRAM controller initialization, linker placement, access latency/contention and DMA visibility. Treat it as a measured resource, not SRAM-equivalent capacity.
- All SHARC NAM source code lives in `sharc-cces/source/nam/`; host tests live in `sharc-cces/tests/nam/`; documentation lives in `docs/nam/`. The PC converter emits a validated N2 v1 binary profile; SHARC does not parse JSON. Kernel-specific prepacking is deferred until the optimized A2-Full layout is measured.
- One active model is executed from internal SHARC memory where practical; cold model data and transfer staging may use external SDRAM after its access path is verified. No preset library or runtime weight repacking in the audio callback.
- Main priority: optimize inference and measure worst-case cycles/sample on ADSP-21489.
- NAM implementation order: shared A2 reference → A2-Full optimized kernel → A2-Lite → A1 → other architectures.
- Eigen usage is replaced by a project-owned math abstraction before SHARC-specific optimization.
- Mandatory SHARC implementation reference: [nocaseguy/hx-stomp-nam](https://github.com/nocaseguy/hx-stomp-nam), implemented for ADSP-21469.

## Development stages

1. **Общий A2 C reference (3 и 8 каналов)**
   - Reconcile the A2-Lite math in NeuralAmpModelerCore with the published algorithm in `nam_a2.c`.
   - Implement an independent portable C reference and own math primitives.
   - Pin Core 0.7.0 / commit `98e6836298529c130241c3a54fc990a2c841f3ec`; add host golden tests.

2. **Binary converter**
   - Implement host converter and N2 v1 container (40-byte header, 32-bit fields, CRC32, float32 Core-order payload).
   - Implement target-side allocation-free header/CRC validation and float32 decode using uint32_t word API (ADSP-21489 has 32-bit addressable words; no uint8_t byte API).
   - Support SlimmableContainer extraction with explicit --variant lite|full; validate the selected nested model's topology and weights.
   - Keep kernel-specific SIMD packing for N2 v2 until the A2-Full execution layout is measured and fixed.

3. **A2-Full SHARC — SIMD/two-PE optimization**
   - Scalar baseline on `feature/nam-a2-scalar` is verified on host and in the simulator; retain it and the reference as correctness oracles.
   - Build isolated 8-channel convolution microkernels first (common 6-tap layers and 15-tap middle layers). Compare output-channel-pair SIMD, pair-major/tap-major layouts and vectorization across frames; verify generated assembly and actual use of both processing elements.
   - Validate independent channel-pair scheduling across both PEs, coefficient/history bank placement and dual-data-access behavior against the linker map. No assumptions about bank placement from source-level declarations alone.
   - Extend the measured kernel to residual transform, input mixin, activation, head and ring-history update; compare numerical error and full-model output with the scalar/reference implementations.
   - Benchmark cycles/sample and min/mean/max/worst-case cycles/block, code/data footprint and deadline headroom on ADSP-21489. First preserve the current 32-frame audio path; then compare 48-frame blocks as a separate supported configuration. Do not treat larger blocks as a reduction in MAC work/sample.
   - Resolve packed-weight storage without assuming a third full copy: evaluate decode-directly-to-kernel-layout or safe in-place transformation. Keep hot packed weights/history internal; move only cold/block-rate data to SDRAM when measured access is safe.

4. **A2-Lite SHARC**
   - Reuse the validated SIMD/two-PE primitives where the 3-channel pair-plus-tail layout benefits; retain a separate Lite schedule where it does not.
   - Optimize for actual memory-bank constraints and measured cycle counts.

5. **A1**
   - Implement required A1 configurations after A2 performance baseline.

6. **Audio integration**
   - Call inference from the existing audio block callback; preserve SPORT/DMA/SRU and current audio block architecture.

7. **Later / deferred**
   - Multi-preset management and cross-repository model streaming remain deferred until the single-model audio path is stable. Selective SDRAM placement for cold data is allowed earlier, but only after controller, linker, DMA and timing validation.

## Current implementation status

- Portable A2 reference supports Lite/Full and has been numerically cross-checked against pinned Core 0.7.0 generic WaveNet on synthetic and real submodels (local verification report).
- N2 v1 host converter now supports standalone WaveNet and SlimmableContainer with explicit variant selection. Converter validates the selected submodel by channel shape.
- N2 target loader has been rewritten around uint32_t words and 32-bit addressable-word counts for ADSP-21489; the previous uint8_t implementation did not compile on target.
- A2 reference now supports independent per-layer history segments plus a separate head ring. The contiguous initializer remains for host and Lite; Full's 23 rings can be mapped to separate linker sections.
- Host C/Python tests and the CCES 2.12.1 Debug/Release builds pass. Lite and Full run through the word loader and reference in the ADSP-21489 simulator with output identical to the host.
- A2-Full reference layout fits in internal memory together with the current application (rings split over several translation units).
- Unoptimised reference cost in the simulator is far above the 9,216 cycles/sample budget (A2-Full ≈ 60,000; A2-Lite ≈ 20,700).
- Scalar backend (traversal-order weight packing, conditional-wrap rings, 32-frame streaming API): host tests for Lite/Full pass, CCES Debug/Release build, A2-Full output in the simulator is bit-exact with the reference. Release cost is 52,933 cycles/sample (reference 60,156), 5.7 times the budget. With three weight copies the internal-memory link depends on object order; see [a2-full-sharc-plan.md](docs/nam/a2-full-sharc-plan.md#scalar-backend-on-adsp-21489).
- First A2-Full microkernel iteration (nam_a2_simd_conv8) passed host/UBSan, CCES Debug/Release, PM/DM placement and Simulator numerical checks, but **failed SIMD code generation**: the actual MAC path is scalar on PEx; the only PEYEN section is unreachable bias-copy code for taps=0. Simulator Release: 597/1,182 cycles for 6/15 taps versus scalar reference 582/1,158. These are isolated convolution-position measurements, not full-model performance.
- Second microkernel iteration is now implemented as tap → input → output, with SIMD_for on the innermost eight-output loop and one history scalar loaded before it. This is intended to expose independent adjacent output-channel MACs to PEx/PEy while preserving per-output accumulation order. Target code generation is not yet verified.
- Explicit paired-ASM iteration now includes `nam_a2_simd_pair_asm_conv2()` and `nam_a2_simd_pair_asm_conv8()`: one PEx/PEy output pair and a four-pair wrapper covering all eight outputs of one convolution position. Pair-major weights, broadcast history and paired bias/output accesses follow the HX programming model without copying its source. Inline-ASM fixed-register operands were corrected to CCES `#` input-clobber constraints. Host regression and target harness cover 6/15 taps, single-pair and full eight-output convolution. This is still not a complete layer or A2-Full model, and the target has not yet been compiled or run in the simulator.

## Acceptance criteria

- Host golden tests against the pinned upstream Core revision.
- Successful target CCES build.
- Worst-case cycles/sample, cycles/block and audio deadline headroom measured on ADSP-21489.
- All per-sample hot-path data (or any explicitly justified exceptions) have measured, deterministic placement; cold/block-rate data may use external SDRAM only after timing and DMA visibility are verified.
- No runtime weight repacking, dynamic allocation or blocking operations in audio processing.
- Stable audio without DMA underrun/overrun while NAM runs in the existing block callback.

Detailed design: [docs/nam-sharc-porting.md](docs/nam-sharc-porting.md).

- Fifth SIMD iteration wraps four sequential PEx/PEy output-pair operations into one complete eight-output convolution position. The target harness reports scalar and assembly cycles for one pair and all eight outputs (6/15 taps). `run-nam-tests.ps1` runs host C/Python + UBSan, builds the full application and isolated SIMD harness in CCES Debug/Release, and collects logs/listings/maps under `../SHARC-NAM-tests/<run-id>/`; it intentionally does not launch the Cycle Accurate Simulator. Run the generated Release DXE manually and save console output. Next development stage: full streaming A2-Full layer/model using dilation-aware circular rings, bank-aware PM/DM layout and fused residual-to-next-ring writes. No audio integration yet.
