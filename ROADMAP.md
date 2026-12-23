# CP100FX — Roadmap

## Current baseline

**DEV_BOARD PN_EB_V1A audio path is operational.** The owner confirmed audible audio at the headphone output after programming STM32 and running SHARC standalone from CCES. The basic AK4621 ADC → ADSP-21489 → AK4621 DAC path is established. Hardware bring-up is not the current workstream.

## Fixed architecture and resources

- STM32F405: device control, UI, peripherals, model transfer.
- ADSP-21489: realtime audio DSP, SPORT3 RX/DMA → processing → SPORT0 TX/DMA.
- AK4621: stereo ADC/DAC.
- External SDRAM MT48LC16M16 is present but explicitly out of scope for the first NAM implementation; the active model and working set must fit in internal SHARC memory.
- Internal ADSP SRAM: 5 Mbit (~640 KiB), reserved for realtime code, DMA, hot states and frequently accessed working buffers.
- All SHARC NAM source code lives in `sharc-cces/source/nam/`; host tests live in `sharc-cces/tests/nam/`; documentation lives in `docs/nam/`. The PC converter emits a validated N2 v1 binary profile; SHARC does not parse JSON. Kernel-specific prepacking is deferred until the optimized A2-Full layout is measured.
- One active model is loaded directly into internal SHARC memory. No SDRAM, preset library or runtime weight repacking in this phase.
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

3. **A2-Full SHARC (первый оптимизированный kernel)**
   - Scalar baseline on `feature/nam-a2-scalar` is verified on host and in the simulator.
   - Next: SIMD experiments.
   - Explicitly compare 3-channel pair-plus-tail packing, alternative channel schedules and vectorization across frames.
   - Measure real cycles/sample and worst-case 32-frame block time on ADSP-21489.

4. **A2-Lite SHARC**
   - Implement own two-PE kernels, paired weight placement and memory scheduling inspired by published hx-stomp-nam results.
   - Optimize for actual internal memory-bank constraints and measured cycle counts.

5. **A1**
   - Implement required A1 configurations after A2 performance baseline.

6. **Audio integration**
   - Call inference from the existing audio block callback; preserve SPORT/DMA/SRU and current audio block architecture.

7. **Later / deferred**
   - SDRAM enablement, multi-preset management and cross-repository model streaming only when explicitly prioritized.

## Current implementation status

- Portable A2 reference supports Lite/Full and has been numerically cross-checked against pinned Core 0.7.0 generic WaveNet on synthetic and real submodels (local verification report).
- N2 v1 host converter now supports standalone WaveNet and SlimmableContainer with explicit variant selection. Converter validates the selected submodel by channel shape.
- N2 target loader has been rewritten around uint32_t words and 32-bit addressable-word counts for ADSP-21489; the previous uint8_t implementation did not compile on target.
- A2 reference now supports independent per-layer history segments plus a separate head ring. The contiguous initializer remains for host and Lite; Full's 23 rings can be mapped to separate linker sections.
- Host C/Python tests and the CCES 2.12.1 Debug/Release builds pass. Lite and Full run through the word loader and reference in the ADSP-21489 simulator with output identical to the host.
- A2-Full reference layout fits in internal memory together with the current application (rings split over several translation units).
- Unoptimised reference cost in the simulator is far above the 9,216 cycles/sample budget (A2-Full ≈ 60,000; A2-Lite ≈ 20,700).
- Scalar backend (traversal-order weight packing, conditional-wrap rings, 32-frame streaming API): host tests for Lite/Full pass, CCES Debug/Release build, A2-Full output in the simulator is bit-exact with the reference. Release cost is 52,933 cycles/sample (reference 60,156), 5.7 times the budget. With three weight copies the internal-memory link depends on object order; see [a2-full-sharc-plan.md](docs/nam/a2-full-sharc-plan.md#scalar-backend-on-adsp-21489).
- Pending: optimized SHARC A2-Full SIMD/two-PE kernel, SPI model transfer, audio integration and hardware measurements.

## Acceptance criteria

- Host golden tests against the pinned upstream Core revision.
- Successful target CCES build.
- Worst-case cycles/sample, cycles/block and audio deadline headroom measured on ADSP-21489.
- Full active model and working state fit in internal SHARC memory.
- No runtime weight repacking, dynamic allocation or blocking operations in audio processing.
- Stable audio without DMA underrun/overrun while NAM runs in the existing block callback.

Detailed design: [docs/nam-sharc-porting.md](docs/nam-sharc-porting.md).
