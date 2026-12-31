# IR / FIRA — mono 4096

## Signal and ownership

Normal A2-Full chain: ADC L → EQ1 → FX1 → NAM → Gate → IR (mono-to-stereo) → EQ2 → FX2 → RV (reserved) → master/expression → DAC stereo. IR does not depend on NAM. In OFF it leaves both input planes unchanged and submits no FIRA jobs. Descriptor is registered in the same static table as NAM; the Audio ISR knows neither module individually.

Source: modules/ir/ir.c, modules/ir/ir.h, board/fira.c, control/ir_registers.c. NAM source moved to modules/nam; algorithm and raw ASM unchanged.

## FIRA driver

ADSP-21489 native 4096-tap single-rate floating-point FIR. One 32-frame job at a time; ring 4096+32-1, causal coefficients h[0]..h[4095], reverse coefficient modifier, circular input, ping-pong output. One TCB of 13 words. See ADSP-214xx HRM FIR accelerator chapter and [legacy reconstruction](legacy_firmware/fir-ir-reconstruction.md). FIRA clock is 200 MHz at the production 400 MHz core clock. The driver owns the read-clear FIRDMASTAT; do not read this register in a continuously refreshing debugger view.

A completed job is consumed at the next audio block, adding 32 samples (about 0.66 ms). No busy wait. Miss or non-finite result latches FAULT, aborts FIRA and returns unchanged dry block. A new boot is required after a fault. Dry/wet transition mixes the current dry block and the previous wet block; no global latency compensation. Engine is not yet a multi-client arbiter.

## States and upload

OFF → WARMING (129 live blocks fully replace history) → FADING_IN (128 samples) → ACTIVE → FADING_OUT (128 samples) → OFF. Inactive coefficients can be loaded in foreground while old IR plays. COMMIT checks CRC32. For an active IR, ACTIVATE now retains the existing circular history, waits for the old FIRA job to complete, submits the next job with the new bank, fades the last old wet block to zero over 32 frames and fades the first new wet block up over 32 frames. There is no dry mix, no repeated warmup and no simultaneous convolution; a short wet-only level dip (64 samples, ~1.31 ms at DEV_BOARD) is intentional. The old bank remains reserved until the first new wet block has been consumed and the fade completed; STATUS stays SWITCHING until then. OFF/cold activation still warms live history normally. No long memory clear, model parsing or SPI in audio ISR. ACTIVATE enables IR automatically. Failed CRC leaves the active bank intact.

Volume raw 0..127, default 82 (shared IR_DEFAULT_VOLUME): (v/127)^2. Maximum user gain is 1 (0 dB); default gain is about 0.4169 (-7.60 dB). The legacy 0.5 multiplier is removed because the single FIR has independent energy normalization and the default Volume already provides attenuation. Energy normalization does not guarantee peak headroom. Pan raw 0..127, center 63; left attenuation for p>63: (127-p)/64; right attenuation for p<63: p/63. Other side unity. Gain changes ramp over one block. PCM24 ingress uses legacy scale 1.19e-7f. Each bank now has independent energy normalization, before this user gain; see below.

## Source-independent coefficient writer

The chain owns aligned backing arrays in cp_ir and the module context owns their lifecycle. A producer gets `cp100fx_ir_context_t *ctx` from `cp100fx_dsp_context(CP100FX_DSP_MODULE_IR)` and calls `ir_stage_begin(ctx)` (nonzero ticket), `ir_stage_write(ctx, ticket, float_pointer, count)` in sequential spans totaling exactly IR_TAPS (4096, zero-pad if shorter), `ir_stage_finish(ctx, ticket)`, then `ir_stage_activate(ctx, ticket)`. Abort releases only the matching staged ticket. A second producer cannot replace an unfinished or pending bank. No raw bank pointer is exposed. The source may be RAM or decoded SPI; no filesystem or wire framing in the writer.

SPI ir_registers.c owns PCM24 decode, wire ID/index and CRC16/CRC32. It uses the same writer and calls finish only after CRC32 verification. Invalid/aborted transfers do not publish their coefficients. Each activated bank has a module ticket independent of the wire upload ID; IR_STATUS stops reporting PLAYING for the old CRC when a RAM activation supersedes it, so STM32 cannot reuse stale PCM identity. DSP3 addresses the IR container at slot 4 (0x14); the bulk body layout is unchanged.

While writing the inactive bank, accumulate E = sum(h[n]^2). Finish computes a per-bank gain 1/sqrt(E), capped at 16 (+24.08 dB); zero-energy input remains silent with gain 1. Reject non-finite coefficients or energy overflow. The cap deliberately leaves nearly silent impulses below unit energy. This is energy normalization for white noise, not peak or perceived-loudness matching. No additional pass through the coefficients, no second coefficient buffer, no sqrt in Audio ISR. The old bank remains unchanged during preparation. The ISR folds the normalization of the *completed* FIRA job's bank into the existing Volume/Pan ramp, keeping the raw user gain between blocks. On a hot swap, the old block uses the old gain and the first new block uses the new gain, with the existing wet-only fade and no warmup.

Example RAM path (foreground, complete padded float array):
```c
cp100fx_ir_context_t *ctx = cp100fx_dsp_context(CP100FX_DSP_MODULE_IR);
unsigned int ticket = ctx ? ir_stage_begin(ctx) : 0u;
if (ticket) {
    if (!ir_stage_write(ctx, ticket, ram_ir, 4096u) ||
        !ir_stage_finish(ctx, ticket) || !ir_stage_activate(ctx, ticket))
        ir_stage_abort(ctx, ticket);
    // On success poll ir_activation_status(ctx, ticket), without waiting in ISR.
}
```

## Resources and verification

12396 SRAM words plus alignment, separate cp_ir section in Block 2 rest. Expected conservative FIRA occupancy about 38% (estimate, not measurement). Runtime NAM + IR is the target; baked NAM fixture and comparative profile omit IR to avoid memory overlap. Verify actual MAP before use.

Host test commands: sh sharc-cces/tests/run_control.sh; make -C sharc-cces/tests/nam test. Added FIRA TCB register model, causal convolution oracle and IR lifecycle/PCM24 tests, including source-independent RAM writes, incomplete/aborted/stale tickets, CRC identity after RAM activation, normalization, capped quiet/zero IR and old/new bank gain during the swap. Host models cannot certify real accelerator timing or DMA pointer semantics.

Target acceptance: CCES normal Release, verify MAP; load impulse with only h[0], verify extra block latency and L/R; repeat with h[4095], then known WAV and repeated replacements. Inspect ir_state, ir_jobs, ir_misses, ir_warm_remaining, fira_last_status (not FIRDMASTAT). Check ISR cycle maxima and no missed audio blocks with live NAM + IR. Compare output to reference convolution, verify pan endpoints, bypass, rejected upload and reset. Isolated GCC C99 IR regression with UBSan passed (exact ir.c, ir_registers.c, test_ir.c and wire.h, host FIRA oracle and simplified SDK/config headers). Target CCES build, MAP, measured foreground preparation cost and hardware acceptance remain pending.

### Runtime fault diagnosis

IR_FAULT is latched intentionally: an unqualified FIRA abort must not allow DMA buffer reuse. Subsequent IR_BEGIN/DATA/COMMIT/ACTIVATE report IR_AUDIO_FAILED rather than a generic unavailable/invalid image if the module is faulted. Inspect ir_state, ir_jobs, ir_misses, ir_fault_reason (1 block size, 2 DMA deadline, 3 nonfinite output, 4 DMA submit), ir_fault_fira_status (captured before abort) and the request words volume_request/pan_request in the debugger. The owner reported loss of Volume/Pan and repeated DSP error after re-entering the IR browser; the hardware cause is not yet established. Do not mask the deadline fault or restart FIRA blindly. The SPI PCM24 receiver decodes spans of 16 coefficients into the same foreground bank writer, reducing per-sample call overhead without changing PCM, CRC, wire geometry or audio ISR.

Isolated host IR regression (GCC C99, UBSan, FIRA oracle and simplified SDK/config headers) passed for unity maximum gain, normalized bank writes and latched error reporting. The receiver regression also exercises the scalar wire register mapping; target SPI and FIRA remain to be checked.

Context migration: IR is MONO_STEREO; it consumes L, uses the duplicated L dry pair during fades, and returns independent pan L/R. Debugger diagnostics formerly exposed individually are now `ir_ctx.ir_state`, `ir_ctx.ir_jobs`, `ir_ctx.ir_misses`, `ir_ctx.ir_warm_remaining`, `ir_ctx.ir_fault_reason`, `ir_ctx.ir_fault_fira_status`, `ir_ctx.volume_request`, `ir_ctx.pan_request`; FIRA registers/driver and state machine are unchanged. Section and per-array alignment remain cp_ir, verify actual MAP. The current DSP3 scalar and bulk contract is documented in [spi-control.md](spi-control.md).


## Shared accelerator manager v1
IR now uses `dsp/accel_resource` request/submit/poll/retire, not direct driver calls. The chain initializes the exclusive domain once and services completions at valid block entry. IR holds its claim through warmup, active, fading out and final DMA completion. The existing one-block output delay, bank swap, normalization and dry fallback remain. No qualified shared hardware schedule yet; fault quarantines domain. See [design](design/fira-resource-manager.md). Re-run TestBench IR and full chain timing before acceptance.
