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

## First SIMD convolution microkernel: iteration 1 result

The initial `nam_a2_simd_conv8()` implementation used an outer loop over output channels, with nested tap/input loops. It was numerically correct, and its PM weights / DM history placement was verified, but CCES 2.12.1 did **not** vectorize the computational loop.

The local verification report (ADSP-21489 Cycle Accurate Simulator, CCES 2.12.1 / cc21k 8.16.1.0) established:

- Host `make test` and `sanitize-ubsan`: PASS with GCC 8.1 and 15.1.
- CCES Debug and Release builds: PASS, 0 errors and 0 warnings.
- Simulator comparison against an independent scalar reference: 0 mismatches for 6- and 15-tap cases in both Debug and Release.
- PM/DM placement and 64-bit alignment: PASS. History/output were in DM; weights/bias were in PM.
- SIMD code generation: FAIL. Release's computational MAC loop used only PEx, with one MAC per instruction and eight outputs calculated sequentially. The only `PEYEN` section was a compiler-generated bias-copy path for `taps == 0`, unreachable because the function accepts only 6 or 15 taps. Debug was also scalar.
- The Release scalar kernel measured 597 cycles (6 taps) and 1,182 cycles (15 taps); the scalar reference measured 582 and 1,158 cycles respectively. These are one convolution position, not a full layer/model, and do not establish real-time performance.

The first iteration is therefore a **scalar correctness/measurement probe**, not a SIMD kernel. Do not infer vectorization from the presence of `PEYEN` somewhere in a listing; the actual MAC sequence must be inside the enabled SIMD region and use both PEx and PEy.

## Second SIMD convolution microkernel iteration

The second iteration changes loop order while preserving each output's accumulation order:

- Initialize `output[0..7]` from `bias[0..7]`.
- Iterate `tap -> input_channel -> output_channel`.
- Load one `history[tap][input]` value before the output loop.
- Put `SIMD_for` directly on the innermost eight-output loop.
- Update `output[out] += history_value * weights[(tap * 8 + input) * 8 + out]`.

This makes the eight adjacent output-channel iterations independent and gives each iteration contiguous PM coefficient access, while the shared history scalar is reused across the output loop. The per-output summation order remains tap-major then input-channel-major, matching the scalar oracle.

This source transformation is a hypothesis, not proof of SIMD. The acceptance gate remains inspection of generated Release and Debug assembly: the computational MAC loop itself must be inside `PEYEN`, and the listing must demonstrate paired PEx/PEy computation for adjacent output channels. If CCES still emits scalar code, stop and inspect compiler constraints / consider a different explicit SIMD formulation; do not extend to full layers or integrate into audio.

The second iteration retains the original API, PM/DM split, 64-bit alignment requirements, non-overlap contract and internal-SRAM-only placement. Re-run host tests, UBSan, CCES builds, simulator numerical checks and the same cycle measurements for 6 and 15 taps. Compare cycles with iteration 1, but do not claim real-time suitability from this isolated microkernel.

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

## Third SIMD microkernel iteration: HX-style output-channel pairs

The pinned HX reference `nocaseguy/hx-stomp-nam` commit
`5b4388bebaa836b6b0b78805409818898ede46cd`, file
`src/sharc/nam_a2_simd.asm`, explicitly assigns output channel `2p` to PEx
and `2p+1` to PEy for the same time sample. It broadcasts the history value
to both elements and stores coefficients in an interleaved pair-major stream.
It does **not** process two adjacent time samples simultaneously.

Three isolated microkernels are now available:
- scalar control: `nam_a2_scalar_conv8_control()`;
- iteration 2: `nam_a2_simd_conv8()`, conventional `[tap][input][output]`
  weights and SIMD_for over the output loop;
- iteration 3: `nam_a2_simd_pair_conv8()`, pair-major
  `[pair][tap][input][lane]` weights, with explicit even/odd accumulators.
  `nam_a2_simd_pair_pack_weights()` performs the one-time conversion.

Iteration 3 is a C experiment only. Whether CCES maps the two accumulators to
PEx/PEy must be proven in the actual MAC-loop assembly. Packing is not part of
per-sample timing; measure it separately. The target harness is
`sharc-cces/tests/nam/target/nam_a2_simd_bench.c`. Run identical Release
settings for all three variants, verify PM/DM placement and numerical error,
and report kernel cycles separately from packing cost. No reference source was
copied.

## Fourth SIMD microkernel iteration: explicit paired-MAC candidate

`nam_a2_simd_pair_asm_conv2()` is an isolated target candidate for one adjacent output-channel pair. It consumes history in DM `[tap][input]`, pair-packed coefficients in PM `[tap][input][lane]`, two adjacent DM bias words and two adjacent DM output words. The host regression invokes it for all four pairs; the standalone target harness measures one pair at a time.

The inline assembly fixes the addressing roles: I1 plus BDCST1 broadcasts one history value to PEx and PEy; I13 reads adjacent coefficient lanes from PM; I4 loads the bias pair; I0 stores the output pair. Its MAC instruction is written as a single multifunction operation (`F12 = F0 * F4, F8 = F8 + F12`). The multiplier Y operand must use F4–F7 (the corresponding R4–R7 register encoding); F1 is illegal in this operand position. With PEYEN enabled, the corresponding shadow-register operation executes on PEy. The pipeline preloads its first operands, initializes F12 to zero (the zero-mixin equivalent of HX's initial mix-in product), executes the counted MAC loop and drains the final product. The loop issues one speculative paired coefficient/history prefetch, so each pair has a two-word coefficient guard and history has one guard word. MODE1 is saved/restored around the SIMD section with transition NOPs.

**Validation status updated by harness v5 (24.12.2026):** the owner ran the isolated Release DXE in the ADSP-21489 Cycle Accurate Simulator. The result block reported `status=2`, `checks=18`, no failure, and both 6-/15-tap single-product, direct-pair and conv8 checks passed. The measured Release costs were pair 105/180 cycles and conv8 499/808 cycles for 6/15 taps. This supersedes the earlier unverified status below. The host implementation remains a scalar semantic fallback; the target ASM is still only one convolution position and has not been validated as a complete layer or on hardware. Preserve the generated listing inspection and longer measurement profile as follow-up characterization, not as prerequisites to acknowledging the v5 numerical pass.

The first CCES 2.12.1 build exposed two assembler issues in this candidate: the inline assembly did not include `def21489.h`, so the symbolic MODE1 bit names were unresolved; and the multiplier Y operand used F1, outside the permitted R4–R7 register range. The source now includes the ADSP-21489 definition header in the inline-assembly stream and uses F4 for the PM coefficient lane (with S4 in the PEy shadow register file). The owner subsequently confirmed that the application builds successfully in both Debug and Release. Release reports one assembler anomaly warning for MODE1 writes and two unrelated Code Analysis "No return" warnings; the hot loop uses internal SHARC memory, so the MODE1 warning is not currently treated as a blocker. This build-only observation predates harness v5. The later v5 simulator result above confirms numerical parity for the isolated pair/conv8 cases; generated-listing inspection and a longer measurement profile remain useful follow-up characterization.

No HX source is copied. This candidate implements the public SHARC SIMD/broadcast programming model independently.


## Fifth iteration: four-pair convolution using explicit PEx/PEy MAC

The explicit pair kernel has been corrected to follow the CCES inline-assembly
operand contract: clobbered fixed registers are supplied as input operands
(using the `#` constraint), not as output operands. The kernel uses one
broadcast DM history stream, interleaved PM coefficient pairs, a paired DM
bias load/store, and restores MODE1 after the SIMD section. The pipelined
loop processes the requested `taps * 8` products without shifting the count
or reading a speculative extra pair.

`nam_a2_simd_pair_asm_conv8()` now schedules all four adjacent output pairs
(0/1, 2/3, 4/5, 6/7) for one 8-channel convolution position. Each pair is
computed with PEx and PEy active; the four pairs are sequential. The
pair-major coefficient layout remains
`[pair][tap][input][lane]`. This is a complete eight-output convolution
position, but **not** a complete A2 layer or A2-Full model.

The host regression covers the 8-channel wrapper as well as the individual
pair function for 6- and 15-tap cases. The CCES harness reports scalar versus
assembly timings for both a single pair and the four-pair 8-output operation.
The test runner builds the application and isolated harness in Debug and
Release, collects DXE/map/assembly artifacts, and writes all output beneath
`../SHARC-NAM-tests/<run-id>/`. The Cycle Accurate Simulator is still a
manual step; a successful build must not be reported as a simulator pass.

### Required local gate

1. Build both configurations with the checked-in runner.
2. Inspect the generated assembly: confirm the actual MAC instruction is
   within the PEYEN + BDCST1 region, the PEy shadow accumulator is updated,
   coefficient and bias pair addressing is correct, and MODE1 is restored.
3. Run the isolated DXE in the ADSP-21489 Cycle Accurate Simulator. Require
   all 6-/15-tap checks to pass and compare scalar/pair/conv8 cycles.
4. Save the Debug/Release listings, map files, simulator console output and
   runner summary in the run folder.

This iteration deliberately does not claim real-time suitability. The next
implementation stage is a full 23-layer streaming backend using the HX
architecture as a design reference: dilation-aware circular ring placement
so taps are read directly rather than gathered, bank-separated PM weights and
DM histories/scratch, fused residual output plus next-layer ring write, and a
head path that consumes accumulated activations without a separate copy pass.
The scalar backend and independent reference remain correctness oracles.
Do not connect this kernel to the audio callback until the complete model
passes numerical, memory-map and worst-case cycle gates.


## Test runner diagnostics (December 2026)

The `run-nam-tests.ps1` runner uses the .NET `ReadToEndAsync()` pattern for
stdout and stderr, draining both redirected streams concurrently to avoid
pipe-buffer deadlocks. Output is displayed and written to the step log after
the child process exits; while it runs, a 15-second heartbeat reports elapsed
time and child-process CPU time. This deliberately favors reliable process
execution over PowerShell `DataReceived` event callbacks, which caused an
early-exit regression in the first streaming implementation.

Before launch, the runner prints the executable, working directory and log
path. Process creation failures are recorded as `START_ERROR`; other
supervision exceptions are recorded as `PROCESS_ERROR`. The top-level runner
continues to collect a summary for handled host/CCES step failures. A heartbeat
with nearly unchanged CPU time indicates little CPU activity, but cannot by
itself diagnose an Eclipse workspace lock, hidden dialog or blocked child.

The runner recognizes both `ccesc.exe` (CCES 2.12.1 installation used for this
project) and legacy `eclipsec.exe`, including explicit `-CcesExe`, `CCES_EXE`,
`CCES_HOME` and `ADI_CCES_HOME` configuration. It still builds only; simulator
execution remains a manual step.


## Simulator result capture without stdout

The first standalone harness used `printf()` for cycle reports. The owner
confirmed that the CCES Cycle Accurate Simulator Console showed only DXE load
messages; the simulated program reached the library post-`main()` idle loop,
but no stdout transport was configured. An empty Console therefore cannot be
interpreted as a harness pass or failure.

The target harness now exports a global volatile result block named
`g_nam_a2_simd_bench_results`. Inspect it in CCES Expressions after the
program reaches `.lib_prog_term_loop`; no UART, semihosting or printf
redirection is required. `magic == 0x4e414d42` means the block is complete.
`status == 2` means all 512 numerical checks passed; `status == 3` means a
check failed, with `failure_taps` and `failure_code` identifying the case.
`status == 1` means the harness did not finish.

The `cycles[2][4][3]` array stores cycles/call as
`[tap case: 0=6, 1=15][kernel: 0=scalar pair, 1=ASM pair,
2=scalar conv8, 3=ASM conv8][statistic: 0=min, 1=average, 2=max]`.
`checks_completed` counts successful numerical checks and `checksum` stores
the final checksum. Rebuild the isolated harness and rerun it in the
ADSP-21489 Cycle Accurate Simulator before evaluating this candidate.


## Release debug symbols and simulator PrimIO output

The isolated paired-ASM harness now uses both result channels:
- `g_nam_a2_simd_bench_results` remains the authoritative machine-readable result
  block for Expressions/Memory;
- after all correctness checks and cycle measurements have completed, the
  harness prints a compact summary once with `printf()` and explicitly calls
  `fflush(stdout)`. The failure path also prints the completed failure fields.
  No console I/O occurs inside a measured kernel interval.

The project Release configuration keeps compiler optimization enabled
(`-O`) and now also enables compiler and assembler debug information
(`-g`). The SHARC compiler manual explicitly supports `-O -g`: optimization
remains active, while global variables and source-level line information are
available (local variables are not guaranteed to be debuggable). This is
intended to make the Release result structure visible without changing the
optimized kernel code generation mode.

For runtime text output, CCES SHARC uses PrimIO, not ARM semihosting:
`printf` writes through the `__primIO` breakpoint, which the debugger/simulator
must service. In the simulator debug configuration, ensure the automatic
`__primIO` breakpoint is enabled. Look for output in the CCES **Console** view
(the runtime Console, not merely the build log). The final newline and
`fflush(stdout)` force the buffered output before `main` returns.

The benchmark still records cycles before calling `print_results()`; the
PrimIO halt/host transfer therefore cannot contaminate the reported kernel
measurements. The Release link continues to use the normal runtime libraries;
the Debug System Libraries linker option is not enabled merely to obtain
symbols or PrimIO output.


## Paired-ASM simulator failure: loop trip count

The first Release simulator run with the memory/PrimIO result channels completed
and reported `status=3`, `failure_taps=6`, `failure_code=2`, `checks_completed=0`. This
is a numerical mismatch in the 8-output ASM wrapper before any cycle measurement;
zero cycle fields are expected and are not performance data.

The initial investigation incorrectly attributed the mismatch to an off-by-one
in the hardware-loop count. That explanation was withdrawn: SHARC counter-based
DO/UNTIL LCE loops execute the specified number of iterations, and the input
count remains `taps * 8`. The pipeline prefetches the next history word and
coefficient pair during each iteration, including the final iteration; this
requires explicit guard storage after the history vector and each packed
coefficient pair. The later per-lane diagnostics and isolated one-product check
are intended to separate initialization, PE lane, addressing and accumulation
errors. Do not treat the count adjustment as a confirmed correctness fix.


### Follow-up: first ASM mismatch diagnostics

The owner reran the candidate after removing the pre-loop `R1 = R1 - 1` decrement;
the 6-tap wrapper still reports `failure_code=2` with zero completed checks.
Therefore the loop-count change did not resolve numerical correctness, and the
previous off-by-one explanation is not established as the root cause.

The target harness now uses result version 2 and records the first mismatching
output channel (`failure_index`), scalar expected value, and ASM actual value
(`failure_expected` / `failure_actual`). For `failure_code=2`, the pair is
`failure_index / 2` and the lane within that pair is `failure_index % 2`.
These diagnostics are captured immediately after the four-pair wrapper returns
and printed through PrimIO. Use them to distinguish a PEx-vs-PEy lane problem,
a pair-offset/addressing problem, and a broader accumulation problem before
changing the instruction schedule again. No SIMD correctness or performance
claim is valid until the target numerical checks pass.


### Paired-ASM follow-up: first lane-localized mismatch (24.12.2026)

The owner ran result-version-2 Release DXE in the ADSP-21489 Cycle Accurate Simulator. It reports `status=3`, `failure_taps=6`, `failure_code=2`, `checks_completed=0`. The first mismatch is output channel 3 (pair 1, PEy lane): scalar expected `-0.614656`, ASM actual `-0.560906`. No cycle data was collected.

The pair-kernel tail was compared instruction-by-instruction with the pinned HX reference. HX drains the pipelined multiplier result with a standalone `F8 = F8 + F12`; the candidate had instead issued another `F12 = F0 * F4` in that final instruction. The tail has now been changed to the standalone drain and its source comment corrected. This is a targeted schedule-alignment change, not a confirmed root-cause fix. Rebuild the Release harness and rerun the simulator. Do not interpret cycles until the 6- and 15-tap numerical checks pass.


### Build provenance and diagnostic output hardening (24.12.2026)

The target harness result structure is now version 3 and includes build ID `0x53494d33`. It prints the build ID/version and the first mismatch index/expected/actual values through PrimIO, in addition to retaining them in the volatile result block. This distinguishes a fresh harness from earlier version-2 DXEs and makes the lane diagnostic visible in Console when PrimIO is serviced.

The runner builds from a disposable staging copy, deletes each configuration output directory before invoking the ADI `-cleanBuild`, and uses a fresh workspace per run. It does not pull Git updates: the checkout must be updated by the owner first. The runner now records SHA-256 hashes for the checkout inputs, staged sources, and Release harness DXE in `build-inputs.txt`, and prints the exact simulator DXE path. Load `artifacts/cces-simd-bench/Release/cp100fx_sharc.dxe`, not the similarly named application DXE under `artifacts/cces-app`. This proves which input and output were used; it does not prove numerical correctness.


## Paired-ASM pipeline initialization and isolated lane checks (24.12.2026)

The explicit pair kernel now initializes the pipelined product register before
entering the hardware loop. After preloading the first broadcast history value
into F0 and its paired coefficient into F4, it executes `F12 = F0 - F0`.
Because the history load is broadcast under BDCST1, this establishes a zero
initial product in both processing elements; the first MAC iteration therefore
adds zero to the bias rather than stale register contents. This is the
zero-mixin equivalent of the HX schedule, whose corresponding initial F12
contains the real mix-in product.

The pipelined schedule issues one paired coefficient prefetch and one history
prefetch beyond the products accumulated by a pair invocation. Pair-packed
weights therefore reserve a zero guard pair per output pair: stride is
`taps*16 + 2` words, rather than `taps*16`. History provides one readable
guard word after `taps*8` samples. The packer writes the coefficient guard,
and the 8-channel wrapper advances by the padded pair stride. Callers must
reserve the history guard word. Guard values are fetched by the pipeline but
are not accumulated.

The target harness result block is version 4, build ID `0x53494d34`. Before
cycle measurements it prints individual checks for an isolated one-nonzero-
product pair (PEx and PEy independently), each of the four direct pair-kernel
calls (both lanes), and each of the eight output channels from the conv8
wrapper. Both 6- and 15-tap cases are covered. Direct pair checks precede the
wrapper checks. The wrapper is repeated 256 times per tap case to exercise
MODE1 save/restore and repeatability. Each wrapper invocation prints its
iteration PASS line; the first also prints all eight channel comparisons.
Expected successful count: 522 grouped checks. Cycle measurements start only
after all numerical checks pass.

No simulator or CCES result is claimed by this source change. Rebuild and run
the isolated Release harness; require version 4 / build ID `0x53494d34`,
status PASS, 522 checks and nonzero cycle measurements.


## Target harness PM pointer qualifiers (24.12.2026)

The first Release harness build after the version-4 diagnostics update stopped
at `nam_a2_simd_pair_asm_bench.c:133`: `check_direct_pair()` kept the selected
pair-weight address in a generic `const float *`, but
`nam_a2_simd_pair_asm_conv2()` explicitly requires `const float pm *`.
The target harness now preserves the PM address-space qualifier in all three
local pair-weight pointers (input initialization, scalar oracle and direct
pair call). This is a target C address-space type correction; it does not
change the packed data layout, assembly kernel, test sequence or benchmark
build ID. A fresh CCES Release harness build is required before simulator
testing. The `ea2547` MODE1 warning is separate from this compile error.


## Harness progress output is phase-based (24.12.2026)

The target harness no longer prints a PASS line for every conv8 repetition or
every successful lane. For each tap count it prints one summary after the
single-MAC test, one after all four direct pairs, and one after all 256 conv8
repetitions (2,048 channel comparisons). Detailed lane/channel values are
printed only on failure. This keeps the console readable without reducing
the numerical checks or changing the version-4 result structure.

Benchmark execution also prints START/DONE around each of the four measured
methods (`scalar_pair`, `asm_pair`, `scalar_conv8`, `asm_conv8`). In
particular, after `CHECK conv8 ... PASS`, the `BENCH scalar_pair ... START`
marker shows that execution has entered the scalar timing workload; its DONE
marker confirms completion. Each report still performs 9 samples × 4,096
kernel calls, so simulator execution can take noticeably longer than the
correctness phase. No progress output is emitted from inside timed loops.


## Short simulator harness profile (24.12.2026)

The previous version-4 harness used 256 repeated conv8 correctness calls per tap
count and measured every method with 9 samples × 4,096 calls. That workload is
unnecessarily expensive in the ADSP-21489 Cycle Accurate Simulator (the owner
reported roughly an hour in Release and substantially longer in Debug).

Harness version 5 / build ID `0x53494d35` keeps the same isolated single-product,
four direct-pair and full eight-channel numerical checks, but repeats the conv8
wrapper only 4 times per tap count to exercise MODE1 save/restore and repeatability.
The benchmark now uses 3 samples × 32 calls per method. Min/average/max are
reported as cycles per call using those 32-call batches. This reduces timed
kernel invocations from 294,912 to 768 across both tap counts and all four
methods (384× fewer), while keeping measurement batches long enough to amortize
the EMUCLK read overhead. The expected correctness counter is now 18 grouped
checks: 9 for each tap count (1 single-product, 4 direct-pair, 4 conv8 calls).

Console output remains phase-based: one PASS line for single-MAC, one for all
four direct pairs, and one for the four conv8 repeats per tap count. Benchmark
START/DONE markers remain around each measured method. No output is emitted
inside timed loops. This is a fast diagnostic profile, not a high-confidence
statistical characterization; if measurements are noisy, increase the sample
or iteration macros locally for a dedicated performance run.


## Paired-ASM simulator result and A2-Full real-time assessment (24.12.2026)

### Confirmed isolated-kernel result

The owner ran harness version 5 (build ID `0x53494d35`) from the isolated Release DXE in the ADSP-21489 Cycle Accurate Simulator. The result block reported `status=2`, `checks=18`, `failure_taps=0`, `failure_code=0`. Both 6-tap and 15-tap cases passed the single-product, all-four-direct-pair and full conv8 wrapper checks. The measured min/average/max values were identical in this run.

| Operation | Taps | Scalar cycles/call | Paired ASM cycles/call | Speedup | Cycle reduction |
|---|---:|---:|---:|---:|---:|
| One output pair | 6 | 140 | 105 | 1.33× | 25.0% |
| One output pair | 15 | 284 | 180 | 1.58× | 36.6% |
| Eight outputs (four pairs) | 6 | 629 | 499 | 1.26× | 20.7% |
| Eight outputs (four pairs) | 15 | 1,205 | 808 | 1.49× | 33.0% |

These are isolated convolution-position measurements, not complete layer, model, callback or hardware measurements. Harness v5 uses only 3 samples × 32 calls; treat the result as an initial simulator baseline, not a high-confidence statistical characterization. The user loaded the runner's `artifacts/cces-simd-bench/Release/cp100fx_sharc.dxe`. The simulator output also showed each correctness phase and each benchmark phase completing. No claim is made here that the assistant ran CCES or the simulator.

### Estimated convolution-only cost for A2-Full

The supported A2-Full topology contains 21 six-tap convolution layers and 2 fifteen-tap layers. Applying the measured eight-output ASM cost to one convolution position per layer per sample gives:

| Component | Count | Cycles each | Estimated cycles/sample |
|---|---:|---:|---:|
| 6-tap conv8 | 21 | 499 | 10,479 |
| 15-tap conv8 | 2 | 808 | 1,616 |
| **All convolution positions** | **23** | — | **12,095** |

At 450 MHz and 48,828.125 samples/s, the raw budget is 9,216 cycles/sample (294,912 cycles per 32-frame block; 20.48 µs/sample; 655.36 µs/block). Thus the measured-kernel projection for convolution alone is 12,095 cycles/sample, 387,040 cycles/32-frame block, or 131.2% of the entire raw deadline. It exceeds the raw budget by 2,879 cycles/sample (31.2%), before residual transforms, activations, head, ring maintenance, callback/audio I/O, interrupts and other overhead.

For comparison, the same weighted sum using the scalar conv8 microkernel is 15,619 cycles/sample. The paired ASM reduces this isolated convolution estimate by 3,524 cycles/sample (22.6%, 1.29×). This is a useful gain, but not enough to meet the deadline. The isolated pair-kernel speedups must not be extrapolated to the full scalar backend's 52,933 cycles/sample: that figure includes a different complete streaming implementation and different surrounding work.

The absolute minimum requirement is to bring all convolution positions below 9,216 cycles/sample, even if every non-convolution operation were free. That means at least a further 23.8% reduction from the current 12,095-cycle estimate. The real target must be lower: reserve an explicit budget for residual/head/activation/ring/audio work and worst-case margin, then set the convolution target to the remainder. For example, a 20% reserve would leave 7,373 cycles/sample for all convolution positions; this is a planning target, not a measured system budget. The current short simulator profile should be repeated with longer batches before optimizing against small cycle differences.

### Implementation plan: from microkernel to streaming backend

Do not wire the current conv8 wrapper directly into the audio callback. It is correct for one convolution position, but the complete model needs an end-to-end schedule and a lower total cost.

1. **Freeze the microkernel baseline.** Keep scalar control and paired ASM as independent controls. Preserve the 6-/15-tap numerical tests, MODE1 save/restore coverage and packed-weight/history guard contracts. Run a longer Release measurement profile (more samples and iterations) and retain the listing/map/DXE provenance. Confirm the generated MAC sequence and PEYEN/BDCST1 region in the actual Release listing.
2. **Design the production memory layout before writing the full loop.** Build a single-model SRAM inventory for N2 receive/staging, final packed weights, 23 dilation-aware layer rings, head ring, scratch, audio buffers, stack and heap. Avoid three full weight copies. Evaluate decode directly into final pair-packed layout or safe reuse of the receive buffer. Keep hot history/state in DM and pair coefficients in PM where the linker map and dual-access rules permit; split ring banks across translation units as already required by the linker.
3. **Implement one complete streaming layer.** Use dilation-aware circular addressing so taps are read directly, with no gather/copy pass. Integrate convolution, bias/activation, residual 1×1 transform and next-layer ring write. Compare a straightforward implementation against fused scheduling; preserve the scalar/reference path as the numerical oracle. Validate ring wrap, reset and block-boundary invariance.
4. **Scale to all 23 layers and the head.** Use the exact A2-Full dilation sequence and layer dimensions. Avoid intermediate activation copies; pass or store outputs directly into the next layer's ring. Fuse the head path where it eliminates redundant movement without changing numerical behavior.
5. **Optimize schedule and memory traffic using end-to-end measurements.** Compare pair-major/PM layout, bank placement, circular versus mirrored rings, residual fusion and instruction scheduling. Optimize the weighted total across 21 six-tap and 2 fifteen-tap layers, not a single attractive microbenchmark. Include packing cost separately from steady-state inference.
6. **Run complete model gates.** Compare every output against the independent reference for multiple signals, resets, ring wraps and 32-frame block sequences. Measure cycles/sample and per-block min/mean/max plus high-percentile/worst observed values; inspect map, stack/heap and SRAM headroom. Repeat under the actual Release configuration.
7. **Integrate into audio only after the model passes.** Keep SPORT/DMA/SRU and the 32-frame block unchanged. First measure the full callback in the simulator, then on DEV_BOARD under DMA/interrupt load using EMUCLK. Accept only if worst-case block cycles stay below 294,912 with explicit margin and no numerical regressions.

The 7,373-cycle convolution example assumes a 20% overall reserve and is only an initial engineering target. Replace it with a measured non-convolution budget once a complete layer/model implementation exists. Simulator figures are estimates; final real-time acceptance is the on-board worst-case deadline with SRAM placement and DMA contention.


## First complete streaming-layer implementation (24.12.2026)

A first layer-level implementation has been added on `feature/nam-a2-full-streaming`:
- `nam_a2_stream_layer_process8()` in `sharc-cces/source/nam/nam_a2_stream_layer.c/.h` processes one 8-channel sample through a complete layer: writes the current input into that layer history ring, performs the dilated convolution directly from the circular ring, adds the mono input mixin, applies LeakyReLU, accumulates the activation into the head-sum vector, applies the residual 1×1 transform and residual bias, then emits the next-layer signal. The final layer can return its activation without a residual transform.
- Convolution coefficients use the existing padded pair-major layout from `nam_a2_simd_pair_pack_weights()`; residual coefficients use the scalar backend `[input][output]` layout. Per-channel accumulation order is tap-major then input-channel-major, matching the scalar backend.
- The layer reads dilation-spaced ring columns directly. It does not gather them into a temporary contiguous history buffer. The implementation is currently C pair-major code, **not** a PEx/PEy assembly kernel; it is a correctness and memory-traffic baseline for a future strided SIMD kernel.
- `test_a2_stream_layer.c` has been added to the host C suite. It compares against an independent scalar layer oracle for 6 taps / dilation 3 and 15 taps / dilation 13, exercises more than three ring traversals, checks activation sum and residual output, and covers the no-residual final-layer mode. The Makefile now builds and runs this test.

**Initial validation status (updated 24.12.2026):** the owner ran the Release DXE in the ADSP-21489 Cycle Accurate Simulator. Both target cases passed: 6 taps/dilation 3 for 60 frames and 15 taps/dilation 13 for 561 frames; 5,589 comparisons completed; `magic=0x4e415354`, `status=2`, `failure_code=0`. Measured layer time was 1,075 cycles/sample (6 taps) and 2,089 cycles/sample (15 taps). This confirms the C streaming-layer implementation and harness on the cycle-accurate target simulator. It is not hardware validation and does not validate the separate hand-scheduled paired-ASM kernel. Host/UBSan and Debug-build status are not inferred from the simulator console.

### Next work on the layer

1. Run `make clean test` and `make sanitize-ubsan` in `sharc-cces/tests/nam/`; correct any compile or numerical failures.
2. Build the application and a dedicated layer harness in CCES Debug/Release. The new source must be included in the CCES project; inspect the Release map for layer code, history ring, pair-packed PM weights and stack use.
3. [x] Add and run the target harness against an independent scalar oracle for both tap sizes, representative dilations, ring wrap, residual and final-layer paths.
4. [x] Obtain the first cycle-accurate profile: 1,075 cycles/sample (6 taps) and 2,089 cycles/sample (15 taps). For the 21 × 6-tap + 2 × 15-tap topology, a simple layer-only extrapolation is 26,753 cycles/sample. This is about 2.90× the 9,216-cycle raw sample budget, before head/dispatch/audio overhead; it is a projection from isolated layer calls, not a measured full-model run.
5. Next optimization: implement a dilation-aware PEx/PEy pair kernel that reads directly from the circular history ring (including tap-to-tap wrap) and consumes pair-major PM weights. Keep the current C implementation as the correctness fallback/oracle. Extend the target harness to run both backends on identical vectors and report parity plus per-layer cycles. Verify MODE1 restoration and all loop/pointer boundary cases. Do not use the existing contiguous-history ASM routine as if it were already ring/dilation aware.
6. Before scaling to 23 layers, complete a linker-backed memory inventory. The known reference history is 50,960 words (203,840 bytes), scalar packed weights are 12,146 words (48,584 bytes), and the previous N2 receive buffer was 12,156 words. Pair-packed convolution storage adds two guard words per output pair per layer; calculate the exact combined footprint from actual converter/loader ownership and verify it in the Release map rather than assuming all buffers coexist or can alias safely.

### Provisional A2-Full weight/history inventory

For the supported topology (21 × 6-tap and 2 × 15-tap layers):

| Object | 32-bit words | Bytes | Placement intent |
|---|---:|---:|---|
| Convolution weights, source layout | 9,984 | 39,936 | staging only |
| Convolution weights, padded pair-major | 10,168 | 40,672 | PM, hot |
| Residual weights | 1,472 | 5,888 | PM, hot |
| Rechannel, biases, mixins, head weights/bias/scale | 690 | 2,760 | PM, hot |
| **Final pair-packed model weights** | **12,330** | **49,320** | **PM, hot** |
| 23 layer rings + head ring | 50,960 | 203,840 | split internal DM/PM blocks as linker permits |
| Existing N2 receive buffer | 12,156 | 48,624 | staging; placement TBD |

The pair-packed convolution storage adds exactly 184 guard words (736 bytes) relative to the 12,146-word scalar packed model. The pair-packed model total is 12,330 words. If the N2 receive buffer and final pair-packed weights coexist, the listed receive + final-weight + history objects total 75,446 words (301,784 bytes), approximately 46.1% of the ADSP-21489 163,840 32-bit-word internal SRAM capacity. This is only an aggregate lower-bound inventory: it excludes application code/data, stack/heap, audio DMA buffers, scratch and alignment/fragmentation. It does not prove that the objects fit the actual LDF memory blocks.

The existing linker experiment showed that a three-copy scalar arrangement (receive + source + packed) is sensitive to link order, while reusing the receive buffer for the scalar packed weights linked. The current pair packer requires distinct source and destination pointers and its destination is 184 words larger than the scalar model. Therefore **in-place receive-buffer reuse is not yet established for the pair-packed layout**. Evaluate a receive buffer with at least 12,330 words of capacity, safe decode/packing into final PM, or cold staging in verified SDRAM. Keep the 23 history rings split across translation units. The final choice must be proven by the Release linker map.

## CCES streaming-layer target harness (24.12.2026)

A standalone ADSP-21489 harness is provided at
`sharc-cces/tests/nam/target/nam_a2_stream_layer_bench.c`. The Windows
`run-nam-tests.ps1` runner stages a minimal CCES project containing
`nam_a2_simd.c` (for the existing pair-weight packer),
`nam_a2_stream_layer.c`, their headers and the harness. It preserves the
generated system/LDF, builds Debug and Release DXEs, and leaves the checkout
untouched. The Release artifact is
`artifacts/cces-stream-layer/Release/cp100fx_sharc.dxe` under the external
`SHARC-NAM-tests/<run-id>/` report directory.

The harness compares the target C layer against an independent scalar oracle
for 6 taps/dilation 3 and 15 taps/dilation 13; repeated ring wrap; residual
output and final-layer activation-only output; per-channel output and
activation sum; exact history contents and write-position progression. It
also reports a short isolated cycles/sample profile for each case.

The volatile global `g_nam_a2_stream_layer_results` remains available in
CCES Expressions if stdout is unavailable. Completion marker:
`magic=0x4e415354`; `status=2` means numerical checks passed and
`status=3` means failure. Harness build ID: `0x53545231`.

**Validation status:** source and runner are prepared, but the updated runner
has not yet been executed by the owner and the new DXE has not yet been run in
the simulator. A successful CCES build is not a simulator pass. Run the
Release DXE in the ADSP-21489 Cycle Accurate Simulator and return the full
console output (or the global result structure if stdout is unavailable).
Only after numerical parity and Release map review should the strided PEx/PEy
kernel be attempted.


### First owner-run streaming-layer simulator result (24.12.2026)

The owner loaded the Release DXE from
\`SHARC-NAM-tests/20261224_234230/artifacts/cces-stream-layer/Release/cp100fx_sharc.dxe\`
and ran it to completion in the ADSP-21489 Cycle Accurate Simulator.

\`\`\`text
CHECK streaming_layer taps=6 dilation=3 PASS frames=60 (residual + final mode, ring wrap)
CHECK streaming_layer taps=15 dilation=13 PASS frames=561 (residual + final mode, ring wrap)
magic=0x4e415354 build_id=0x53545231 version=1 status=2 checks=5589
failure_taps=0 dilation=0 code=0 frame=0 channel=0 expected=0 actual=0
cycles taps=6 min=1075 avg=1075 max=1075 cycles/sample
cycles taps=15 min=2089 avg=2089 max=2089 cycles/sample
A2 streaming-layer target tests: PASS
\`\`\`

This validates the C streaming-layer path and target harness in the cycle-accurate simulator. It does not validate physical hardware timing or the separate paired-ASM path. No host/UBSan result is inferred from this console excerpt.

For the known 21 × 6-tap + 2 × 15-tap topology, the isolated layer-only projection is
\`21*1075 + 2*2089 = 26,753 cycles/sample\`. Against the 9,216-cycle raw sample budget this is approximately 2.90× over budget, even before head, callback, dispatch and audio I/O costs. Therefore the C baseline is a correctness milestone, not a real-time implementation.

Next kernel must be dilation-aware and operate directly on the circular ring: for each output pair, traverse 8 contiguous input channels per tap, then advance by dilation with correct wrap. Preserve the current C function as fallback. Target tests compare C-layer outputs, activation sums and ring state with the scalar oracle; ring SIMD raw convolution is compared on every frame, and MODE1 is sampled before/after every ring-kernel call. Report C-layer cycles/sample and ring-kernel cycles/call for both 6/15-tap cases. The previous contiguous-history paired-ASM harness result is not sufficient evidence for this ring kernel.


## Dilation-aware ring SIMD convolution (24.12.2026)

A first PEx/PEy ring convolution entry point has been added:
`nam_a2_simd_pair_asm_ring_conv8()`. It consumes the existing pair-major
weights and traverses the layer history ring directly. The C outer loop owns
tap-to-tap dilation and wrap; the inner assembly MAC processes one 8-channel
column for one adjacent output pair. It intentionally drains the eighth MAC
without a ninth speculative load, because the final ring column has no
readable guard column.

The target harness has been extended to compare the ring SIMD convolution
against the independent scalar convolution oracle on every frame of the
existing 6-tap/dilation-3 and 15-tap/dilation-13 wrap tests. It also reports
an isolated ring-kernel cycle profile separately from the complete C layer.
The harness build ID is now `0x53545232`.

**Not yet validated:** CCES compilation, generated assembly/listing, simulator
numerical parity, the harness's MODE1 preservation check and timing. The new ring kernel is not
wired into the production layer path. The current C layer remains unchanged
and is still the fallback. Do not treat the prior v5 contiguous-history ASM
measurements as validation of this ring implementation.


The updated v2 harness also reads MODE1 immediately before and after each
ring-SIMD invocation and fails with `failure_code=9` if the value changes.
With this check, a complete pass is expected to report 11,178 comparisons.


## HX-style continuous A2-Full pipeline port (25.12.2026)

The owner approved adapting the GPL-3.0 implementation from
[nocaseguy/hx-stomp-nam](https://github.com/nocaseguy/hx-stomp-nam). The
repository now carries the GPL-3.0-only license and third-party notices.

### Implemented source artifacts

- `sharc-cces/experiments/nam/nam_a2_full_pipeline.asm` contains the complete
  two-processing-element pipeline source:
  - special dilated-ring geometry, with `L=(K-1)d+1` columns and
    `S=(K-1)(d-1)+1` write step;
  - continuous `K*8` traversal with circular DAG addressing rather than
    per-tap C dilation/wrap work;
  - paired PEx/PEy accumulation for adjacent output channels;
  - pair-major PM weights and mixin/bias setup;
  - residual 1x1 fused with writes to the next layer history ring;
  - per-layer activations/head accumulation and the 16-tap head.
- `nam_a2_full_pack.py` builds pair-major blocks and ring/table metadata,
  places each layer's history opposite its weights in the conservative
  ADSP-21489 block-1/block-3 pools, and encodes a segmented N2P1 image.
- `test_nam_a2_full_pack.py` covers ring-time mapping, pair interleave,
  memory non-overlap, bank separation and N2P1 header/CRC.

### Integration boundary

N2P1 is experimental and does not replace N2 v1. The current
`nam_a2_blob_load_words()` loader accepts N2 v1 Core-order payloads only.
A target N2P1 loader (or a proven allocation-free repacker) is required before
the optimized pipeline can consume models from the current transfer path.

The assembly retains the HX reference addresses (`MODEL=0xC0100`, scratch
`0xC0000`, code `0x8C200`). Although it is outside `source/`, the
CCES project's recursive root source entry originally included
`experiments/`; the first owner-run CCES 2.12.1 build therefore attempted to
assemble it in both the application and streaming-layer harness and failed
on upstream assembler syntax. Both Debug and Release root source entries
now explicitly exclude `experiments`, and a host test protects that
boundary. The ASM is currently not part of the default DXEs and is not yet
adapted to the CCES assembler dialect.

The ADSP-21469 memory/linker setup is not assumed to be interchangeable with
ADSP-21489. A dedicated CCES project, a CCES-compatible source port and an
isolated ADSP-21489 LDF are required. The Release map must prove code
placement, PM/DM bank access, stack/heap and all reserved buffers before
the assembly is enabled in any executable.

### Validation status

No CCES build, target assembly listing, Release linker map, simulator parity or
cycle result is claimed. Keep the C reference and validated C streaming layer
as correctness oracles. The previously tested per-tap
`nam_a2_simd_pair_asm_ring_conv8()` is rejected as the production architecture:
the owner-run profile showed it slower than the complete C layer.

Next gates: create an ADSP-21489-specific LDF, validate the assembly and listing,
implement N2P1 loading without redundant model copies, add a complete 23-layer
target harness with long wrap/reset/output/head/MODE1 checks, inspect Release
memory placement and measure cycles/sample. Integrate only after numerical,
memory and deadline gates pass. SPORT/DMA/SRU and the 32-frame callback remain
untouched.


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


## CCES 2.12.1 assembler port — first isolated project

The first syntax-port iteration is isolated under
`sharc-cces/experiments/nam/` as the `nam_a2_full_pipeline` CCES project.
The canonical assembly source remains
`nam_a2_full_pipeline.asm`; the normal application project continues to
exclude the whole `experiments/` tree.

The source no longer uses the upstream `.equ`, absolute
`.section <space> <address>` or `.space` forms. It uses CCES SHARC
directives: `#define` for assembly-time constants,
`.SECTION/DM namscr;` and `.VAR` for scratch, and
`.SECTION/PM/NW namcode;` for normal-word executable code. Exported symbols
use the SHARC C ABI underscore prefix. MODE1 bit operations pass numeric
masks rather than symbolic OR expressions.

The DO/UNTIL instructions retain the documented SHARC hardware-loop form
with an end-of-loop label. If CCES 2.12.1 still rejects one, use the exact
assembler diagnostic before changing the control flow or loop endpoint.

The dedicated LDF maps code at `0x8C200`, scratch at
`0xC0000..0xC00FF`, and reserves the 420-word runtime model
metadata/head-ring window at `0xC0100..0xC02A3`. The scratch bank is
separate from the two block-1/block-3 model pools. The model image remains
runtime-loaded; the linker reservation is not initialized content.

The project includes a minimal idle `main()` solely to permit a standalone
DXE/linker-map build. It does not call `_nam_reset` or `_nam_process`.
Therefore a successful Debug/Release build and listing are only the syntax
and link-placement gate. The owner must provide the first CCES 2.12.1 build
diagnostics and Release map before numerical harness work begins. No CCES
build or simulator result is claimed by this source change.
