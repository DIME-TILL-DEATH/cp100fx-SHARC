# Trained A2-Full validation and IRQ/ABI review

Branch starts from dev f87a1ba. No production dispatch, SPORT/DMA routing, shared protocol or default Release behavior changed. Owner confirmed the isolated trained-model target PASS at bbee023. The ISR/dispatcher gate remains open.

## Trained target test (CCES 2.12.1)

Use the same public A2.nam as the [host comparison](profile-400.md), pinned at NeuralAmpModelerCore commit 98e6836298529c130241c3a54fc990a2c841f3ec, or a local compatible model. No model weights are committed. From the repository:

```sh
cd sharc-cces/tests/nam
make clean
make test-c
python3 prepare_trained.py /path/to/A2.nam
```

Record model SHA256, Core CRC32 and packed CRC32. Generator uses the existing packer and independent chronological Core-order float32 reference (not the packed schedule). The probe is deterministic: impulses, low-amplitude and full-range pseudorandom input, final silence. 7168 samples, beyond the approximately 6346-sample receptive field. Both model and oracle are compiled from the ignored generated header. This is inference from zero state, not NAM Core prewarm or sample-rate conversion. The isolated probe is not paced by SPORT; the timing budget uses DEV_BOARD's 48,828.125 Hz, without 48 kHz resampling.

In CCES select **SDRAM**. For the historical v3 run at bbee023, .cproject set the test flags. The merge-ready .cproject restores normal builds: manually set CP100FX_NAM_PROFILE=1 in C and ASM and CP100FX_NAM_TRAINED=1 in C to reproduce, alongside existing CP100FX_SDRAM_BRINGUP=1. Generate the local fixture before building; remove both test flags afterwards. Clean and build. Inspect MAP: trained initialized data 12639+7168 words and baseline 7168 words in Block 2, total 26975 words plus report and ordinary data. Check stack/heap and all fixed NAM/DMA symbols; do not assume fit before actual link. Confirm SDRAM staging at MS0 and successful RAM report. No trained data are written by CRT into uninitialized SDRAM. Load DXE, run without breakpoints, suspend after completion. READY stays high; no DMA or sound.

Inspect g_nam_profile: version=3, samples=7168, blocks=672 (224 per variant), image_crc matches generator. status=5 means numerical/observed MODE1 checks passed, not ISR safety or deadline proof. For each of baseline/scheduled/folded record min/avg/max, invalid, changes, mismatches, reference_failures, baseline_failures, reference_max_abs_error, reference_esr, max_abs_error, esr, mode1_before/after and mode1_failures. Status -2: invalid/constant output or invalid timing; -3: scheduled not bit-identical; -4: reference, baseline tolerance or MODE1 failed; other loader status as in profile-400.md.

Provisional gates (not tuned from new measurements): each sample abs(error) <= 1e-5 + 1e-4*abs(expected), ESR <= 1e-8 against independent reference and for candidates vs baseline; scheduled must be bit-identical; folded may differ. No NaN/Inf, nonconstant output, unchanged MODE1 at every reset/process boundary. Report timing separately: max < 262144 for kernel-only deadline. Restore regular audio by removing both flags from C/ASM and clean rebuild. Host fixture-mode check optional after generation: make clean; make test-c CFLAGS="-std=c99 -O2 -Wall -Wextra -Werror -pedantic -DCP100FX_NAM_PROFILE=1 -DCP100FX_NAM_TRAINED=1". Host uses a stub MODE1 and fake ticks; no target evidence.

## Source-level ABI inventory

Reviewed nam_pipeline_abi.asm, nam_process.inc, nam_fast.inc, nam_a2_full_pipeline.asm, cp100fx_audio_hw.c and generated app_IVT.s. Both bridge entry points use leaf_entry/leaf_exit for CCES software return frame; inner raw calls use hardware CALL/RTS. Static abi_save[51] occupies 51/64 words. Primary R0-R15 saved as 32-bit words. B0/B1/B13, L0-L9 and L13, I0/I1/I2/I4-I9/I13, M0-M3/M5/M6/M9-M12 and MODE1 saved/restored. This covers explicit primary DAG operands in both processing schedules and reset. B restored before I, since B writes can also update I. I6/I7 and I13 are especially important for C stack/frame conventions; do not remove saves without checking the actual CCES ABI. No explicit MR/PX access in raw code. Hardware loops use LCNTR/DO/LCE; balanced normal exits assumed, not arbitrary asynchronous context preservation.

MODE1 is saved and restored; bridge clears PEYEN/BDCST1/IRPTEN, sets RND32/CBUFEN, waits one instruction, raw kernel enables SIMD/broadcast internally and turns them off before return. Entry assumes scalar primary bank and expected C runtime modes. Bridge does not save PEy S-register state, alternate DAG/data banks, low eight bits of 40-bit registers, ASTAT/STKY or hardware loop/PC stacks as an asynchronous context switch would. The C ABI and ISR dispatcher must be distinguished. The trained mode checks MODE1 equality before and after calls only; no full register or interrupt-context test. Need inspect exact CCES 2.12.1 compiler/dispatcher listing and runtime configuration, including MMASK, IRPTEN, NESTM, secondary register modes, SIMD and loop stack handling. See ADI [CCES SHARC compiler manual](https://www.analog.com/media/en/dsp-documentation/software-manuals/cces-SharcCompiler-manual.pdf), [SHARC programming reference](https://www.analog.com/media/en/dsp-documentation/processor-manuals/ADSP-2136x_2137x_214xx_pgr_rev2.4.pdf).

## Interrupt ownership and blockers

SPORT3 completion uses adi_int_InstallHandler(ADI_CID_SP3I, audio_dma_isr, 0, true), then enable_interrupts(). Callback unpacks completed RX half, processes, packs TX half; DMA hardware continues independently of IRPTEN. Generated programmable vector pushes STS and jumps to library dispatcher; source in repo does not show dispatcher prologue/epilogue. Runtime SPI polls, not an additional NAM caller. Current bridge masks IRQ during whole raw call (~570 us worst folded); save occurs before mask and restore of MODE1 before final R0 and leaf_exit. Shared save and scratch make recursive/concurrent invocation unsafe. Even moving masking earlier cannot make model/history/global input pointers reentrant. No evidence that standard dispatcher can interrupt raw SIMD safely. Do not remove mask or enable nesting by assumption.

Accepted ownership for initial integration: one inference caller, audio ISR only, non-nested execution; all load/prepare/reset outside callback while DMA stopped or explicitly quiesced. This avoids foreground NAM blocking audio and makes maximum nonpreemptible interval measurable. If other IRQ latency requirements cannot tolerate the measured interval, revisit foreground handoff or a verified SIMD-safe dispatcher; neither is implemented. Before production: capture actual entry MODE1/MMASK and dispatcher save/restore, validate register canaries and loop/stack preservation in ISR context, measure RX/TX DMA phase, missed blocks, full ISR including packing/unpacking and contention; ensure safe reset/activation. Do not equate synthetic or trained isolated PASS to ISR PASS.

Status: isolated trained target PASS confirmed below; full ISR context and trained MAP/DXE review pending.

## First target startup report

Owner observed version=3, status=-1, blocks=0; SDRAM report status=5, PMCTL=0x00d20010, EPCTL=0xf1, SDSTAT0=8, SDCTL=0x2b051373, SDRRC=0x304d8. No NAM inference occurred. The original exact preset guard rejected the already-selected CCLK/4 divider. Standalone destructive bring-up now accepts this second exact PMCTL value, keeping all other checks and the cold-start requirement. Production guard unchanged. Host regression extended to both presets and rejection of other states. The subsequent trained PASS below confirms the staging/load path works after the change. No second full SDRAM report was supplied, so whether the successful run entered with /2 or /4 is not established. This observation does not establish warm restart safety.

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

Folded worst time 569.5125 us, 85.8475 us remaining in 655.36 us. Same worst cycle count as synthetic v2; 12.68% reduction vs trained baseline. Folded ESR vs baseline about -127.9 dB. The numerical gates are closed for this tested model/probe. Scheduled remains a bit-exact comparator; folded remains the integration candidate. Additional overhead must be <=8124 cycles/block to retain >=10% of the budget. Neither IRQ dispatcher time, DMA contention, foreground context preservation nor end-to-end deadline is measured by v3.

Next: obtain current trained MAP (fixture, baseline, report, stack, hot pools, DMA, nam_workspace), plus generator output if available. Inspect actual CCES linked SPORT3 dispatcher using normal Release DXE (profile build may eliminate the audio startup path): vector selected by ADI_CID_SP3I, dispatcher prologue/epilogue, entry MODE1/IMASK, stack and loop handling, compiler call-site listing. Then design bounded diagnostic invocation of folded from the real SPORT3 handler using the same fixed input and reference, with codec muted/READY high, no foreground NAM call and no unverified changes to interrupt masking. Compare context canaries and MODE1, RX/TX half ownership/sequence and whole ISR cycle budget; compare outputs outside the timed interval when possible. No production dispatch is enabled yet.

## Accepted integration policy and merge boundary

Owner selected folded as the sole normal-build A2-Full path. Baseline and scheduled remain available only in the opt-in A/B/C test profile, with their original measured instruction sequence retained in that profile. Normal assembly excludes baseline, comparison selector and scheduled first-layer path; public normal loader prepares folded SRAM once after each successful canonical N2P1 load. Reset is still mandatory. The input image format, reserved pools and IRQ bridge are unchanged. Normal audio still bypasses NAM until integration; no production SPI or ISR dispatch added. The folded-only code layout and automatic preparation must be checked in the next CCES build/target integration; historical v3 numbers measure the comparative build, not the changed binary.

SHARC audio completion is the only required real-time ISR; other application/control tasks use polling. An optional noncritical LED timer interrupt may be delayed or dropped, not a justification for nested NAM or a SIMD-preemptible dispatcher. Keep current mask around the raw kernel, prohibit nested/reentrant inference and never run load/reset concurrently. Practical ISR context and full block timing validation during integration remains necessary; exhaustive preemption/nesting stress or redesign of the dispatcher is not a gate for this milestone. Verify IRQ/DMA ownership, no lost audio blocks, sufficient deadline margin, and MODE1/context at the actual ISR call site. Do not equate delayed LED service with permission to miss audio completions.

All configurations have test flags off by default; SDRAM retains its existing CP100FX_SDRAM_BRINGUP=1. Local generated fixture is ignored. Merge closes trained parity and static ABI review only; production runtime integration remains the next milestone.
