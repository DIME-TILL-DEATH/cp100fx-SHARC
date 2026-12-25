# Trained A2-Full validation and IRQ/ABI review

Branch starts from dev f87a1ba. No production dispatch, SPORT/DMA routing, shared protocol or default Release behavior changed. The new mode is a test preparation, not a measured result.

## Trained target test (CCES 2.12.1)

Use the same public A2.nam as the [host comparison](profile-400.md), pinned at NeuralAmpModelerCore commit 98e6836298529c130241c3a54fc990a2c841f3ec, or a local compatible model. No model weights are committed. From the repository:

```sh
cd sharc-cces/tests/nam
make clean
make test-c
python3 prepare_trained.py /path/to/A2.nam
```

Record model SHA256, Core CRC32 and packed CRC32. Generator uses the existing packer and independent chronological Core-order float32 reference (not the packed schedule). The probe is deterministic: impulses, low-amplitude and full-range pseudorandom input, final silence. 7168 samples, beyond the approximately 6346-sample receptive field. Both model and oracle are compiled from the ignored generated header. This is inference from zero state, not NAM Core prewarm or sample-rate conversion. The test clock is 48,828.125 Hz on DEV_BOARD, not 48 kHz resampling.

In CCES select **SDRAM**. On this temporary test branch, .cproject already sets CP100FX_NAM_PROFILE=1 in C and ASM and CP100FX_NAM_TRAINED=1 in C, alongside CP100FX_SDRAM_BRINGUP=1. Generate the local fixture before building. Debug and Release are unchanged. Remove the test flags from .cproject before merging back into dev. Clean and build. Inspect MAP: trained initialized data 12639+7168 words and baseline 7168 words in Block 2, total 26975 words plus report and ordinary data. Check stack/heap and all fixed NAM/DMA symbols; do not assume fit before actual link. Confirm SDRAM staging at MS0 and successful RAM report. No trained data are written by CRT into uninitialized SDRAM. Load DXE, run without breakpoints, suspend after completion. READY stays high; no DMA or sound.

Inspect g_nam_profile: version=3, samples=7168, blocks=672 (224 per variant), image_crc matches generator. status=5 means numerical/observed MODE1 checks passed, not ISR safety or deadline proof. For each of baseline/scheduled/folded record min/avg/max, invalid, changes, mismatches, reference_failures, baseline_failures, reference_max_abs_error, reference_esr, max_abs_error, esr, mode1_before/after and mode1_failures. Status -2: invalid/constant output or invalid timing; -3: scheduled not bit-identical; -4: reference, baseline tolerance or MODE1 failed; other loader status as in profile-400.md.

Provisional gates (not tuned from new measurements): each sample abs(error) <= 1e-5 + 1e-4*abs(expected), ESR <= 1e-8 against independent reference and for candidates vs baseline; scheduled must be bit-identical; folded may differ. No NaN/Inf, nonconstant output, unchanged MODE1 at every reset/process boundary. Report timing separately: max < 262144 for kernel-only deadline. Restore regular audio by removing both flags from C/ASM and clean rebuild. Host fixture-mode check optional after generation: make clean; make test-c CFLAGS="-std=c99 -O2 -Wall -Wextra -Werror -pedantic -DCP100FX_NAM_PROFILE=1 -DCP100FX_NAM_TRAINED=1". Host uses a stub MODE1 and fake ticks; no target evidence.

## Source-level ABI inventory

Reviewed nam_pipeline_abi.asm, nam_process.inc, nam_fast.inc, nam_a2_full_pipeline.asm, cp100fx_audio_hw.c and generated app_IVT.s. Both bridge entry points use leaf_entry/leaf_exit for CCES software return frame; inner raw calls use hardware CALL/RTS. Static abi_save[51] occupies 51/64 words. Primary R0-R15 saved as 32-bit words. B0/B1/B13, L0-L9 and L13, I0/I1/I2/I4-I9/I13, M0-M3/M5/M6/M9-M12 and MODE1 saved/restored. This covers explicit primary DAG operands in both processing schedules and reset. B restored before I, since B writes can also update I. I6/I7 and I13 are especially important for C stack/frame conventions; do not remove saves without checking the actual CCES ABI. No explicit MR/PX access in raw code. Hardware loops use LCNTR/DO/LCE; balanced normal exits assumed, not arbitrary asynchronous context preservation.

MODE1 is saved and restored; bridge clears PEYEN/BDCST1/IRPTEN, sets RND32/CBUFEN, waits one instruction, raw kernel enables SIMD/broadcast internally and turns them off before return. Entry assumes scalar primary bank and expected C runtime modes. Bridge does not save PEy S-register state, alternate DAG/data banks, low eight bits of 40-bit registers, ASTAT/STKY or hardware loop/PC stacks as an asynchronous context switch would. The C ABI and ISR dispatcher must be distinguished. The trained mode checks MODE1 equality before and after calls only; no full register or interrupt-context test. Need inspect exact CCES 2.12.1 compiler/dispatcher listing and runtime configuration, including MMASK, IRPTEN, NESTM, secondary register modes, SIMD and loop stack handling. See ADI [CCES SHARC compiler manual](https://www.analog.com/media/en/dsp-documentation/software-manuals/cces-SharcCompiler-manual.pdf), [SHARC programming reference](https://www.analog.com/media/en/dsp-documentation/processor-manuals/ADSP-2136x_2137x_214xx_pgr_rev2.4.pdf).

## Interrupt ownership and blockers

SPORT3 completion uses adi_int_InstallHandler(ADI_CID_SP3I, audio_dma_isr, 0, true), then enable_interrupts(). Callback unpacks completed RX half, processes, packs TX half; DMA hardware continues independently of IRPTEN. Generated programmable vector pushes STS and jumps to library dispatcher; source in repo does not show dispatcher prologue/epilogue. Runtime SPI polls, not an additional NAM caller. Current bridge masks IRQ during whole raw call (~570 us worst folded); save occurs before mask and restore of MODE1 before final R0 and leaf_exit. Shared save and scratch make recursive/concurrent invocation unsafe. Even moving masking earlier cannot make model/history/global input pointers reentrant. No evidence that standard dispatcher can interrupt raw SIMD safely. Do not remove mask or enable nesting by assumption.

Proposed ownership for initial integration: one inference caller, audio ISR only, non-nested execution verified in installed dispatcher; all load/prepare/reset outside callback while DMA stopped or explicitly quiesced. This avoids foreground NAM blocking audio and makes maximum nonpreemptible interval measurable. If other IRQ latency requirements cannot tolerate the measured interval, revisit foreground handoff or a verified SIMD-safe dispatcher; neither is implemented. Before production: capture actual entry MODE1/MMASK and dispatcher save/restore, validate register canaries and loop/stack preservation in ISR context, measure RX/TX DMA phase, missed blocks, full ISR including packing/unpacking and contention; ensure safe reset/activation. Do not equate synthetic or trained isolated PASS to ISR PASS.

Status: source review and target harness prepared; no new CCES build, MAP, simulator or hardware result yet.

## First target startup report

Owner observed version=3, status=-1, blocks=0; SDRAM report status=5, PMCTL=0x00d20010, EPCTL=0xf1, SDSTAT0=8, SDCTL=0x2b051373, SDRRC=0x304d8. No NAM inference occurred. The original exact preset guard rejected the already-selected CCLK/4 divider. Standalone destructive bring-up now accepts this second exact PMCTL value, keeping all other checks and the cold-start requirement. Production guard unchanged. Host regression extended to both presets and rejection of other states. New target result pending; this observation does not establish warm restart safety.
