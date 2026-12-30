# A2-Full: comparison, trained validation and ABI

Folded is the only normal-build kernel. Baseline and scheduled remain available solely via CP100FX_NAM_PROFILE=1 in C/ASM. The ordinary Release build does not require either generated fixture. The [real audio result](audio-isr.md) is the authoritative current performance number; this document retains comparison evidence, algorithm and ABI contract.

## Architecture and selection

8 channels, 23 layers: kernels 14×6, 2×15, 7×6; dilations [1,3,7,17,41,101,239] twice, [1,13], then [1,3,7,17,41,101,239]. 16-tap head, LeakyReLU 0.01, 12146 Core-order float32 weights. [A2 math](a2-lite-math-mapping.md), [N2P1](a2-full-n2p1-format.md). HX adaptation uses adjacent-output paired SIMD, circular rings L=(K−1)d+1, write step S=(K−1)(d−1)+1; opposite SRAM banks for weights/history. Fused residual-to-next-ring write and head sum. Segmented reference history 50960 words, maximum ring 9568 words, no single array larger than a bank.

Scheduled preserves accumulation order, reduces PM fetch contention by scheduling and guard/mixin placement. Folded additionally contracts first-layer input x[j,t]=r[j]*u[t] to Wf[o,k]=Σj W[o,j,k]*r[j]. Six instead of 48 products per pair, saves 168 SIMD multiplies/sample; residual retains eight rechannel outputs. Float32 rounding may differ, all dilations/taps retained. [Layout](../../sharc-cces/source/modules/nam/pipeline/nam_profile_layout.h) adjusts ring modifiers by −2, first layer scalar ring six words, folded rows at offset 336 before original residual matrix at 392. Normal loader transforms SRAM exactly once after each fresh canonical N2P1 load; comparison loader leaves raw layout and prepares selected variant explicitly. Never prepare twice. ABI and input image format unchanged. GPL attribution in [notices](../../THIRD_PARTY_NOTICES.md).

## Trained target PASS (owner report, bbee023, 25 Dec 2026)

SDRAM configuration on DEV_BOARD, isolated before SPORT/DMA. version=3, status=5, blocks=672, samples=7168, image_crc=3525010815 (0xD21B657F). The packed CRC identifies this image; generator SHA256 and Core CRC were not supplied, so do not equate image CRC with Core CRC or claim verified file identity. All 224 blocks per variant executed. For all variants invalid=0, changes=7167, reference_failures=0, baseline_failures=0, mode1_failures=0. MODE1 before/after=16848896 (0x01011800) for all variants; the test checks every reset and process boundary (675 comparisons total).

| Variant | min | avg | max cycles/block | avg / 32 | spare by max at 400 MHz |
|---|---:|---:|---:|---:|---:|
| baseline | 260880 | 260880 | 260892 | 8152.50 | 1252 (0.48%) |
| scheduled | 233740 | 233740 | 233759 | 7304.375 | 28385 (10.83%) |
| folded | 227788 | 227788 | 227805 | 7118.375 | 34339 (13.10%) |

| Variant | mismatches vs baseline | first mismatch | max abs vs baseline | ESR vs baseline | max abs vs C reference | ESR vs C reference |
|---|---:|---:|---:|---:|---:|---:|
| baseline | 0 | 0 | 0 | 0 | 1.19209e-7 | 3.96989e-13 |
| scheduled | 0 | 0 | 0 | 0 | 1.19209e-7 | 3.96989e-13 |
| folded | 6465 | 0 | 6.14673e-8 | 1.61262e-13 | 1.26660e-7 | 4.02146e-13 |

Folded worst time 569.5125 us, 85.8475 us remaining in 655.36 us. Same worst cycle count as synthetic v2; 12.68% reduction vs trained baseline. Folded ESR vs baseline about -127.9 dB. The numerical gates are closed for this tested model/probe. Scheduled remains a bit-exact comparator; folded is the sole normal-build kernel. Additional overhead must be <=8124 cycles/block to retain >=10% of the budget. Neither IRQ dispatcher time, DMA contention, foreground context preservation nor end-to-end deadline is measured by v3.

## Historical milestones (not current timing)

CCES simulator initial Full PASS (17444 checks, max abs 1.19209e-7, 263099 max cycles/block, budget then 450 MHz, no DMA); target synthetic v2 at 400 MHz on 37a7268: baseline 260894, scheduled 233761, folded 227805 max cycles/block, 1280 samples per variant bit-identical. The failed ring-SIMD, x2 and per-layer experiments are closed. Detailed original evidence and static PM/cache estimation: [old full plan](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/blob/2cb873db506e95479b39e370740369cdf639d23b/docs/nam/a2-full-sharc-plan.md), [old profiling report](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/blob/2cb873db506e95479b39e370740369cdf639d23b/docs/nam/profile-400.md), [pre-cleanup harness](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/tree/b01bc07e191fd6696a3228c5e411615795f15c47). Do not use the isolated results as full audio budget.

## Reproduce comparison (CCES 2.12.1)

For synthetic v2, set only CP100FX_NAM_PROFILE=1 in C/ASM on DEV_BOARD Release (no generated fixture); expected g_nam_profile.version=2, status=5, blocks=120, bit-identical outputs. For trained v3 use SDRAM and the additional fixture below. No baked audio flag in either mode.

Use the same public A2.nam as the upstream reference, pinned at NeuralAmpModelerCore commit 98e6836298529c130241c3a54fc990a2c841f3ec, or a local compatible model. No model weights are committed. From the repository:

```sh
cd sharc-cces/tests/nam
make clean
make test-c
python3 ../../../tools/prepare_trained.py /path/to/A2.nam
```

Record model SHA256, Core CRC32 and packed CRC32. Generator uses the existing packer and independent chronological Core-order float32 reference (not the packed schedule). The probe is deterministic: impulses, low-amplitude and full-range pseudorandom input, final silence. 7168 samples, beyond the approximately 6346-sample receptive field. Both model and oracle are compiled from the ignored generated header. This is inference from zero state, not NAM Core prewarm or sample-rate conversion. The isolated probe is not paced by SPORT; the timing budget uses DEV_BOARD's 48,828.125 Hz, without 48 kHz resampling.

In CCES select **SDRAM**. The checked-in .cproject leaves profiles disabled. To reproduce, manually set CP100FX_NAM_PROFILE=1 in C and ASM and CP100FX_NAM_TRAINED=1 in C alongside existing CP100FX_SDRAM_TEST=1. Generate the local fixture before building; remove both test flags afterwards. Clean and build. Inspect MAP: trained initialized data 12639+7168 words and baseline 7168 words in Block 2, total 26975 words plus report and ordinary data. Check stack/heap and all fixed NAM/DMA symbols; do not assume fit before actual link. Confirm SDRAM staging at MS0 and successful RAM report. No trained data are written by CRT into uninitialized SDRAM. Load DXE, run without breakpoints, suspend after completion. READY stays high; no DMA or sound.

Inspect g_nam_profile: version=3, samples=7168, blocks=672 (224 per variant), image_crc matches generator. status=5 means numerical/observed MODE1 checks passed, not ISR safety or deadline proof. For each of baseline/scheduled/folded record min/avg/max, invalid, changes, mismatches, reference_failures, baseline_failures, reference_max_abs_error, reference_esr, max_abs_error, esr, mode1_before/after and mode1_failures. Status -2: invalid/constant output or invalid timing; -3: scheduled not bit-identical; -4: reference, baseline tolerance or MODE1 failed; other negative status values identify staging/loader failures; consult nam_profile.h.

Provisional gates (not tuned from new measurements): each sample abs(error) <= 1e-5 + 1e-4*abs(expected), ESR <= 1e-8 against independent reference and for candidates vs baseline; scheduled must be bit-identical; folded may differ. No NaN/Inf, nonconstant output, unchanged MODE1 at every reset/process boundary. Report timing separately: max < 262144 for kernel-only deadline. Restore regular audio by removing both flags from C/ASM and clean rebuild. Host fixture-mode check optional after generation: make clean; make test-c CFLAGS="-std=c99 -O2 -Wall -Wextra -Werror -pedantic -DCP100FX_NAM_PROFILE=1 -DCP100FX_NAM_TRAINED=1". Host uses a stub MODE1 and fake ticks; no target evidence.


## Source-level ABI inventory

Reviewed nam_pipeline_abi.asm, nam_process.inc, nam_fast.inc, nam_a2_full_pipeline.asm, audio_hw.c and generated app_IVT.s. Both bridge entry points use leaf_entry/leaf_exit for CCES software return frame; inner raw calls use hardware CALL/RTS. Static abi_save[51] occupies 51/64 words. Primary R0-R15 saved as 32-bit words. B0/B1/B13, L0-L9 and L13, I0/I1/I2/I4-I9/I13, M0-M3/M5/M6/M9-M12 and MODE1 saved/restored. This covers explicit primary DAG operands in both processing schedules and reset. B restored before I, since B writes can also update I. I6/I7 and I13 are especially important for C stack/frame conventions; do not remove saves without checking the actual CCES ABI. No explicit MR/PX access in raw code. Hardware loops use LCNTR/DO/LCE; balanced normal exits assumed, not arbitrary asynchronous context preservation.

MODE1 is saved and restored; bridge clears PEYEN/BDCST1/IRPTEN, sets RND32/CBUFEN, waits one instruction, raw kernel enables SIMD/broadcast internally and turns them off before return. Entry assumes scalar primary bank and expected C runtime modes. Bridge does not save PEy S-register state, alternate DAG/data banks, low eight bits of 40-bit registers, ASTAT/STKY or hardware loop/PC stacks as an asynchronous context switch would. The C ABI and ISR dispatcher must be distinguished. The trained mode checks MODE1 equality at call boundaries. The integrated run additionally confirms actual C ISR MODE1 preservation and timing; this is not exhaustive asynchronous-context validation. See ADI [CCES SHARC compiler manual](https://www.analog.com/media/en/dsp-documentation/software-manuals/cces-SharcCompiler-manual.pdf), [SHARC programming reference](https://www.analog.com/media/en/dsp-documentation/processor-manuals/ADSP-2136x_2137x_214xx_pgr_rev2.4.pdf).


## Interrupt ownership

One nonnested SPORT3 RX ISR owns inference. The bridge masks IRQ during raw call; DMA continues independently. No concurrent calls, no model load/reset while active; all control polls, optional noncritical LED timer may be deferred. Do not enable nested or SIMD-preemptible handlers. adi_int_InstallHandler installs audio handler; generated vector pushes STS and goes to library dispatcher; the C body timing excludes dispatcher and C prologue/epilogue. Warm-restart run confirms MODE1 and measured DMA/deadline indicators for baked Release; no exhaustive preemption work required. Revalidate practical ownership and deadline when adding modules or changing activation. This does not prove preservation of every asynchronous register or arbitrary model activation. [Measured audio](audio-isr.md), [current MAP](production-memory.md).

The ABI bridge now waits two explicit NOP instructions after restoring MODE1, before reading abi_save (assembler anomaly 09000022/15000004). Four global ASM routines have explicit .end labels for debug information. No change to kernel arithmetic, save area or IRQ mask policy; rebuild and remeasure on target.
