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
- SHARC NAM source code lives in `sharc-cces/source/nam/`; host tests live in `sharc-cces/tests/nam/`; documentation lives in `docs/nam/`. The PC converter emits N2 v1; an HX-style A2-Full pair packer now emits an experimental segmented N2P1 image. The current target loader still consumes N2 v1 only.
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

3. **A2-Full SHARC — SIMD/two-PE streaming backend and real-time closure**
   - Preserve the scalar backend and portable reference as independent correctness oracles.
   - **Freeze and characterize the paired-ASM microkernel.** The explicit PEx/PEy kernel now passes the owner-run ADSP-21489 Cycle Accurate Simulator numerical harness for 6- and 15-tap pairs and conv8. Initial Release measurements: pair 105/180 cycles and conv8 499/808 cycles for 6/15 taps. Repeat with longer batches, retain Release listing/map/DXE provenance, and confirm the scheduled dual-PE MAC sequence in generated assembly.
   - **Design the final memory layout before the production loop.** Inventory N2 receive/staging, final packed weights, 23 dilation-aware layer rings, head ring, scratch, DMA buffers, stack and heap. Avoid redundant full weight copies; evaluate decode directly into the final pair-packed layout or safe staging-buffer reuse. Keep hot histories in DM and pair coefficients in PM where linker map and dual-access constraints permit. Use SDRAM only for cold/staging data after controller, DMA visibility and access timing are verified.
   - **Implement one complete streaming layer.** Use dilation-aware circular addressing without gather/copy passes. Integrate convolution, bias/activation, residual 1×1 transform and next-layer ring write. Compare fused and straightforward schedules; validate reset, ring wrap and block-boundary invariance against scalar/reference.
   - **Scale to all 23 layers and the head.** Use the exact A2-Full topology and dilation sequence; avoid intermediate activation copies and fuse head work only where numerical parity is preserved.
   - **Optimize the end-to-end schedule and memory traffic.** Tune pair-major/PM layout, bank placement, circular versus mirrored rings, residual fusion and instruction scheduling against the weighted 21×6-tap + 2×15-tap workload. Account for model packing separately from steady-state inference.
   - **Run complete model gates.** Compare full outputs against the independent reference across multiple inputs, resets, ring wraps and 32-frame sequences. Measure cycles/sample, per-block min/mean/max and observed worst case; inspect SRAM footprint, linker map and stack/heap headroom in Release.
   - **Integrate into audio only after full-model correctness and timing pass.** Preserve SPORT/DMA/SRU and the 32-frame block. Measure the complete callback first in the simulator and then on DEV_BOARD under DMA/interrupt load. Acceptance requires worst-case block cost below 294,912 cycles with explicit margin and no numerical regressions.
   - **Real-time budget:** at 450 MHz / 48,828.125 Hz the raw limit is 9,216 cycles/sample. The current isolated conv8 measurements project approximately 12,095 cycles/sample for the 23 A2-Full convolution positions alone (131.2% of the entire deadline), so the current kernel is not yet real-time capable. A provisional 20% reserve for non-convolution work leaves 7,373 cycles/sample for all convolutions; replace this planning target with a measured residual/head/activation/ring/callback budget as the full layer is implemented.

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
- Explicit paired-ASM iteration includes `nam_a2_simd_pair_asm_conv2()` and `nam_a2_simd_pair_asm_conv8()`: one adjacent output pair and four sequential pairs for one 8-channel convolution position. Harness v5 / build ID `0x53494d35` passed in the ADSP-21489 Cycle Accurate Simulator (`status=2`, `checks=18`) for 6- and 15-tap single-product, direct-pair and conv8 checks. Initial Release measurements are pair 105/180 cycles and conv8 499/808 cycles for 6/15 taps. These are isolated simulator microkernel results, not full-layer/model or hardware timings.
- First complete-layer baseline added on `feature/nam-a2-full-streaming`: `nam_a2_stream_layer_process8()` performs dilation-aware circular history reads without a gathered-history scratch copy, convolution, input mixin, LeakyReLU, head activation accumulation and residual transform. It consumes pair-packed convolution weights and is currently C pair-major code, **not** a PEx/PEy kernel. A host regression test was added for 6/15 taps, dilation, ring wrap, residual and final-layer mode; it has not yet been executed. See [A2-Full implementation plan](docs/nam/a2-full-sharc-plan.md#first-complete-streaming-layer-implementation-24122026).
- Next validation gate for this baseline: run the extended `run-nam-tests.ps1`, review host suite + UBSan and CCES Debug/Release, then run the isolated streaming-layer Release DXE in the ADSP-21489 Cycle Accurate Simulator. The harness checks 6/15 taps, dilation 3/13, ring wrap, residual/final-layer paths and activation accumulation; it also records cycles/sample. The C baseline is now target-validated, but its projected 23-layer cost is 26,753 cycles/sample (~2.90× the 9,216-cycle raw budget, excluding head/callback/I/O). Direct-ring dilation-aware PEx/PEy candidate `nam_a2_simd_pair_asm_ring_conv8()` and target parity/timing tests are now prepared (harness v2 / `0x53545232`); keep C as fallback and complete owner-run CCES/simulator validation before 23-layer integration.
- The explicit paired-ASM kernel (`nam_a2_simd_pair_asm_conv2()` + `nam_a2_simd_pair_asm_conv8()`) is numerically validated by the owner in the ADSP-21489 Cycle Accurate Simulator. Harness v5 / build ID `0x53494d35`: `status=2`, `checks=18`, no failures. Initial Release cycles/call: scalar pair 140/284 vs ASM pair 105/180; scalar conv8 629/1,205 vs ASM conv8 499/808 (6/15 taps). These short-profile measurements are an initial baseline, not a complete layer/model or on-board result.
- Applying ASM conv8 costs to the A2-Full topology (21×6 taps + 2×15 taps) projects 12,095 cycles/sample for convolution alone, versus the 9,216-cycle/sample raw deadline. This is 131.2% of the deadline before residual/head/activation/ring/callback costs. A provisional 20% non-convolution reserve leaves 7,373 cycles/sample for convolutions; detailed derivation and the implementation sequence are in [docs/nam/a2-full-sharc-plan.md](docs/nam/a2-full-sharc-plan.md).
- `run-nam-tests.ps1` runs host C/Python + UBSan, builds the full application and isolated streaming-layer harness in CCES Debug/Release, and collects logs/listings/maps under `../SHARC-NAM-tests/<run-id>/`; it intentionally does not launch the Cycle Accurate Simulator. The owner loads `artifacts/cces-stream-layer/Release/cp100fx_sharc.dxe` manually. The owner-run Release target harness has now passed in the ADSP-21489 Cycle Accurate Simulator: 6/3 (60 frames), 15/13 (561 frames), 5,589 comparisons, `status=2`, `failure_code=0`. Measured C-layer cost is 1,075 and 2,089 cycles/sample respectively. This is simulator validation of the C baseline, not physical hardware or ASM validation.


### Ring-aware PEx/PEy convolution candidate (24.12.2026)

- Added `nam_a2_simd_pair_asm_ring_conv8()` as a separate dilation-aware
  circular-ring convolution backend. The C outer loop owns dilation and wrap;
  the inner PEx/PEy MAC processes one 8-channel tap column using pair-major PM
  weights. The existing C streaming layer remains unchanged as fallback.
- Target harness build ID `0x53545232` compares ring-kernel convolution
  outputs against the independent scalar oracle for every frame in 6-tap /
  dilation-3 and 15-tap / dilation-13 cases, including repeated ring wrap.
  It separately reports ring-kernel cycles/call and C-layer cycles/sample.
- This is source preparation only. CCES Debug/Release build, generated
  assembly inspection, simulator parity (including the MODE1 preservation check) and timing remain
  pending owner-run validation. Do not route production inference through the
  new kernel until those gates pass.


### HX-style A2-Full full-pipeline port (25.12.2026)

- Owner approved GPL-3.0 adaptation of [hx-stomp-nam](https://github.com/nocaseguy/hx-stomp-nam);
  this repository now includes GPL-3.0-only licensing and third-party notices.
- Added the full two-PE assembly pipeline source and A2-Full packer. The design
  uses the special ring length/step geometry, continuous tap traversal,
  PEx/PEy adjacent-output pairs, fused residual-to-next-ring writes,
  activation accumulation and head convolution.
- The packer creates pair-major per-layer weight blocks, opposite-bank history
  rings and an experimental segmented N2P1 image. N2P1 is not yet accepted by
  the target runtime; the N2 v1 loader remains unchanged.
- Assembly is kept outside the CCES source root because HX fixed addresses have
  not yet been mapped in the CP100FX ADSP-21489 LDF. No target build, simulator
  parity, Release map or cycle result is claimed.
- The earlier per-tap ring-SIMD helper was measured slower than the complete C
  layer and is not the path forward.
- Next: isolated ADSP-21489 LDF and assembly validation, N2P1 target loader,
  complete 23-layer target parity harness and Release memory/cycle measurements.
  Do not integrate into audio until all gates pass.


## HX-style full-pipeline build isolation (25.12.2026)

The first owner-run CCES 2.12.1 build exposed that the recursive root source
entry compiled `experiments/nam/nam_a2_full_pipeline.asm` in both the
application and streaming-layer harness projects. The source is not yet
adapted to the CCES assembler dialect or an ADSP-21489-specific LDF. The
`experiments` directory is now excluded from both default Debug and Release
source entries, with a host regression test for the exclusion. The C
streaming-layer harness remains the default target validation path. Build
and test the full ASM pipeline only in a future dedicated project with its
own LDF and simulator harness; do not infer ASM correctness from the C
harness build.

## Owner-run host validation follow-up (25.12.2026)

The owner ran `run-nam-tests.ps1` on the current branch. All five compiled C host
test executables passed: reference, N2 loader, scalar, SIMD and streaming-layer.
The Python suite ran 16 tests; 15 passed and
`test_pair_packing_order_and_padding` errored while unpacking
`nam_a2_full_pack._layers(..., simd=True)`. The packer returns four values:
`((blocks, pres), head, head_bias, scale)`; the test incorrectly expected five
top-level values. The same Python error caused both Host clean test and Host
UBSan targets to exit non-zero. The C executables in the UBSan target completed
successfully before the Python suite failed, but the complete UBSan target is
not a pass.

The test now unpacks the four-value structure, and the packer docstring
explicitly describes the SIMD return shape. This is a test/API contract
correction; the packing algorithm and model layout are unchanged. The corrected
host suite and UBSan run still require a fresh owner-run.

The supplied report confirms the application Debug DXE was created
successfully. CCES emitted two non-fatal `ea2547` warnings for the MODE1
register-write latency anomaly in generated assembly from `nam_a2_simd.c`.
The supplied text ends at the start of the application Release build, so no
Release or streaming-harness build result is inferred from this report.


## Owner-run validation after packer test fix (25.12.2026)

The owner reran `run-nam-tests.ps1` on commit `edb576c` (run
`20261225_003942`). The report confirms:

- Host clean test: PASS (C and Python NAM tests).
- Host UBSan: PASS.
- CCES application Debug and Release: both PASS; DXEs created.
- CCES streaming-layer harness Debug and Release: both PASS; DXEs created.
- Target streaming-layer simulator: BUILT_NOT_RUN. The standalone DXEs
  still require a manual Release run in the ADSP-21489 Cycle Accurate Simulator.

This closes the previously reported Python unpacking failure and confirms the
corrected host suite and complete UBSan target. It also confirms the default
application and streaming harness build in both configurations with the
experimental `experiments/` tree excluded. It does not validate the experimental
full-pipeline ASM, full-model numerical parity, Release linker memory fit or
cycles/sample. Do not infer a simulator pass from DXE creation.


## Owner-run streaming-layer simulator v2 result (25.12.2026)

The owner ran the Release standalone streaming-layer DXE from run
`20261225_003942` in the ADSP-21489 Cycle Accurate Simulator. The fresh
harness reports:

```text
CHECK streaming_layer taps=6 dilation=3 PASS frames=60 (C layer + ring SIMD parity, wrap)
CHECK streaming_layer taps=15 dilation=13 PASS frames=561 (C layer + ring SIMD parity, wrap)
magic=0x4e415354 build_id=0x53545232 version=2 status=2 checks=11178
failure_taps=0 dilation=0 code=0 frame=0 channel=0 expected=0 actual=0
cycles C-layer taps=6 min=1075 avg=1075 max=1075 cycles/sample
cycles C-layer taps=15 min=2089 avg=2089 max=2089 cycles/sample
cycles ring-SIMD taps=6 min=1482 avg=1482 max=1482 cycles/call
cycles ring-SIMD taps=15 min=3508 avg=3508 max=3508 cycles/call
checksum=0.852568375
A2 streaming-layer target tests: PASS
```

This supersedes the earlier v1-only target-harness status: v2 numerical
validation and ring-wrap parity passed, including 11,178 checks and the
MODE1-preservation guard. The C complete-layer measurements remain 1,075 and
2,089 cycles/sample for the 6/3 and 15/13 cases.

The ring-SIMD numbers are isolated convolution-call measurements, not
like-for-like complete-layer measurements. Even so, the convolution call
alone costs 1,482 / 3,508 cycles, exceeding the corresponding complete C
layer at 1,075 / 2,089 cycles. The per-tap ring-SIMD implementation is
therefore rejected as a production optimization and must not be integrated
into the layer or audio path. Retain the C layer as the correctness baseline.

This result does not validate the separate HX-style continuous full-pipeline
ASM, a complete 23-layer model, Release linker memory fit, physical-hardware
timing or the 9,216-cycle/sample deadline. The C-only topology projection
remains 26,753 cycles/sample before head/dispatch/audio overhead. Continue
with the isolated ADSP-21489 CCES/LDF port of the continuous pipeline and
require full-model numerical, memory-map and deadline gates before integration.
