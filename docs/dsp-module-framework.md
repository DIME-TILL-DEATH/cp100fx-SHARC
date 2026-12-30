# DSP module framework

Current A2-Full implementation in dev. Full host regressions and paired DSP3 control passed; CCES MAP, target timing and full hardware acceptance remain separate. See [SPI control](spi-control.md).

## Signal and module contract

Fixed A2-Full chain: raw ADC L → EQ1 (mono) → FX1 (mono) → NAM (mono) → Gate gain (mono) → IR (mono-to-stereo) → EQ2 (stereo) → FX2 (stereo) → RV (reserved) → master/expression → DAC. Gate sidechain reads raw ADC L before any processing. The chain converts only L to normalized float32 initially. R is not read. A mono callback sees right=NULL. At the first active stereo-output/processing stage the chain duplicates the current L into R as the dry stereo input; if none, final output duplicates L. This is equivalent to expanding at NAM output and applying identical Gate gain to both channels, without the second multiplication. Bypass, model warmup and fault fallback on A2-Full use L duplicated, never ADC R. Comparative NAM profile keeps its independent historical path. The integer mono gain-only path avoids float conversion and applies volume once; normal processed mono output quantizes once and counts clips/invalid per DAC channel. Stereo output quantizes both planes.

## One operations interface

`cp100fx_dsp_ops_t` contains type, channel shape, storage size (C sizeof units), init/reset/needs_process/process/set_parameter and optional sidechain; every callback receives explicit context (`void *`, const for needs_process). `cp100fx_dsp_module_t` is a binding (position ID, ops, ctx, required channel shape, assignable). MONO is L-only, MONO_STEREO consumes L and produces stereo (IR), STEREO operates on both planes. Choose separate ops and typed state for each supported shape at binding; no sample-by-sample mode switch or stereo emulation of mono. A2-Full does not reorder slots. `cp100fx_dsp_assign(slot, ops)` validates shape and memory admission and refuses replacement of fixed modules. It allocates from the common SRAM pool, never accepts caller-owned FX state. Empty slots have NULL ops/context. Assignment is serialized in foreground; the old instance is disabled and the ISR acknowledges idle before foreground releases it. `cp100fx_dsp_assignment_status` reports completion or error; new instances start OFF. Same ops is an idempotent no-op.

Fixed NAM/IR/Gate typed contexts and separately aligned SRAM buffers are owned by the chain (nam_ctx, ir_ctx, gate_ctx). No module-global mutable lifecycle state or separate FX vtable. Loaders obtain the actual typed context from `cp100fx_dsp_context(id)` and pass it to preparation/activation routines. Fixed ASM NAM symbols/ABI and the board FIRA driver remain exclusive hardware/kernel resources, not multiple reentrant engines. Preserve qualified memory sections and separate alignment of coefficient, history and output buffers. Dynamic shared FX SRAM manager is implemented in memory/fx_pool.c; see [FX slots](fx-modules.md). No allocation, wait or large reset in Audio ISR; init/reset are performed in foreground before publication or with exclusive ownership. Foreground may prepare private controls and publish one aligned request/snapshot generation; the ISR owns runtime history. Process returning 0 or negative leaves its input block unchanged; fault latches unavailable. Mono expansion is chain routing, not module output in that return contract.

## NAM lifecycle

modules/nam/nam.c owns the folded ABI bridge, model state and diagnostic variables. Baked model is optional, copied into canonical staging and validated through the original loader; init/reset and 224 zero blocks occur before DMA and READY. Ordinary builds start without a model and accept [runtime N2P1 loading](control-architecture.md). Comparative profile has no chain NAM module.

Requests sampled at start of processing a block. Enable is distinct from dry monitor. A future resource manager must reserve NAM CPU before enabling (including WARMING), and release it only after OFF or a latched fault is acknowledged. State values: OFF=0, WARMING=1, FADING_IN=2, ACTIVE=3, FADING_OUT=4, FAULT=5. Status=2 means model prepared, not necessarily running. A startup-ready baked model starts ACTIVE, as in previous listening test. On disable, fade current mono L output to mono dry over four 32-frame blocks (128 samples, ~2.62 ms at DEV_BOARD), then OFF stops all inference. If reversed before OFF, reverse ramp without resetting history. On re-enable after OFF, run 224 live-input blocks (~146.8 ms) while output stays mono dry, then fade in over four blocks. Feed-forward finite receptive field (~6347 samples) is shorter than 7168 samples, so stale history is replaced; no raw reset or long prewarm in foreground with DMA active. Model replacement waits for OFF or FAULT before changing banks. Cancel during warmup immediately stops inference, next request restarts full warmup. Faults (nonfinite output/MODE1 mismatch/wrong nonzero block length within chain capacity) latch status and use dry path, no automatic retry. A fault may cause abrupt fallback; fade is for normal enable/disable. Monitor remains a dry L bench control, not a CPU bypass. INPUT accepts zero only; R selection is removed.

## APIs and CCES

cp100fx_dsp_set_parameter(CP100FX_DSP_MODULE_NAM, CP100FX_DSP_PARAM_ENABLE, 0/1) publishes request; return 1 means accepted request, not active acknowledgement. MONITOR accepts 0/1; INPUT accepts only 0 (L). Outside an SPI update, bench tests can use debugger variables (writes are single aligned words, no API calls required).

- nam_ctx.enable_request: 0 hard bypass, 1 enabled. Wait for state acknowledgement.
- nam_ctx.state: lifecycle above; nam_ctx.warm_remaining: number of live blocks remaining.
- nam_ctx.bypass: dry monitor, not CPU bypass; no right-channel selector.
- nam_ctx.status, crc, blocks, mode1_before/after unchanged diagnostic meanings; blocks count actual successful runtime kernel calls including warming/fades/monitor, not startup zero prewarm.
- cp100fx_dsp_output_clips replaces cp100fx_nam_audio_clips; counts both output channels. cp100fx_dsp_output_invalid counts NaN at final quantizer. Kernel NaN is caught before output, reflected in NAM status.
- cp100fx_audio_perf unchanged. Reset measurement epoch via cp100fx_audio_perf_reset_request=1 after state settles, to separately measure OFF, ACTIVE and transitions.

Generate fixture as in [audio-isr](nam/audio-isr.md); set CP100FX_NAM_AUDIO_TEST=1 in Release C only. Checked-in .cproject stays default off, no fixture required. Test default gain-only build as well. Keep one audio ISR and do not call reset/prepare from debugger while running.

## Acceptance

1. Build normal Release without local header; verify exact gain-only and no NAM calls despite enable request. Build opt-in Release with fixture CRC E9506891; check MAP and compare wet sound/levels, MODE1 and performance with prior verified 230444 cycles max.
2. While running, set enable_request=0, observe FADING_OUT then OFF, blocks stops increasing while audio_perf.blocks grows. Reset stats and capture OFF epoch. Re-enable, WARMING -> FADING_IN -> ACTIVE, blocks grows, no new raw reset, dry -> wet without abrupt normal switching. Repeat/cancel/reverse; test monitor, raw R rejection and L-only bypass. Debugger halts may affect DMA; measure uninterrupted epochs.
3. Capture peak whole measured handler during transitions and stable wet; all deadline/DMA/MODE1 indicators zero. Budget 262144, aim <=235929 with dispatcher reserve. Existing numbers are historical, not new framework results. Recheck MAP including 64-word stereo scratch and module table.
4. Host test_dsp_chain / test_dsp_chain_off use actual chain/module with stub ASM/loader; verify routing, lifecycle, request reversal, warm cancellation, clipping, NaN and MODE1 fault latches, no calls without model. Both focused host tests passed with GCC -O2/-Wall/-Wextra/-Werror/-pedantic and UBSan -O1 on copies of the ten source/dependency files verified against Git blob hashes at a73a5c3. Historical isolated results; current full host CI also passes (see ROADMAP). Host tests do not certify raw NAM history flushing or hardware timing.

Current paired STM32 integration and dynamic model transport are implemented; measured CPU admission remains future work.

## IR module

The module lives in `modules/ir/ir.c` and uses the independent `board/fira.c` peripheral driver. No direct IR or NAM calls from the audio ISR. See [FIRA lifecycle and resource contract](ir-fira.md). Normal Release supports runtime NAM + IR; baked NAM and comparative profile omit IR.

## Optional input sidechain

The descriptor has one optional read-only `sidechain(ctx, left, right, frames)` callback. The chain snapshots `needs_process()` once per block, calls all active sidechain callbacks on the normalized, untouched ADC L (right=NULL; no synthesized R for sidechain in A2-Full), then runs the serial process callbacks with the same snapshot. No module-specific logic in the Audio ISR; no pointer retention, new tasks or second audio chain. NAM and IR leave sidechain null. Gate detects raw L, applies its gain to mono L after NAM before IR; this avoids the IR's one-block latency and leaves its tail intact. See [gate](gate.md).

## Assignable FX slots

EQ1, FX1, EQ2 and FX2 use the same context-aware operations as fixed modules; the chain's required channel shape selects MONO or STEREO. No per-effect build flags. All seven native modules provide separate MONO/STEREO callbacks and typed contexts, with true mono L processing, shared control preparation, one-plane scratch for mono, dynamic SRAM reuse and live assignment. Both variants are compiled from source/modules, without a standalone library link or adapter; not selected by per-effect build flags. [FX slots](fx-modules.md). NAM/IR/Gate context migration and mono signal routing are implemented in dev; host tests exercise lifecycle and sidechain/slot routing. CCES MAP and ISR peak cycles still require target qualification.

## Assignable FX ownership and lifetime

Only one assignment may be pending across all slots. Preflight includes the old allocation as reclaimable, without modifying it. Failed admission leaves the old instance untouched. For replacement or detach, foreground publishes ENABLE=0 then RETIRING; the ISR continues normal callbacks until needs_process is false, then writes QUIESCED and skips the slot. Foreground control_service releases old storage, allocates/initializes/resets the new instance while the ISR skips it, and publishes context/ops followed by BOUND. No old/new double processing or memory compaction. During transition parameter writes and context lookup for that slot are rejected; other slots remain available. Failed initialization leaves an empty slot and releases the extent. Do not retain context pointers across service. This is safe under the existing single-core nonnested audio ISR and serialized foreground assumptions. Current assignable algorithms are CPU-only; any future asynchronous accelerator needs an idle contract that includes DMA completion before this mechanism may reclaim its buffers. SPI assignment is implemented via DSP3; CPU timing admission is not.


## A2-Full extension — dedicated EQ positions

The owner requested dedicated EQ1 and EQ2 and a reserved RV (no reverb in CCES). The approved chain is EQ1 (mono) → FX1 (mono) → NAM → Gate gain (raw ADC L detector) → IR → EQ2 (stereo) → FX2 (stereo) → RV (reserved, no ops) → master/DAC. DSP3 wire slots follow order 0..7; internal nonzero IDs remain allocator keys. EQ1/EQ2 accept only EQ or detach, start empty and allocate from the existing pool on assignment. Resonance Filter is only assignable to mono FX1; host-only stereo oracle remains for regression/research, not A2-Full admission. EQ/Master EQ remain in internal generic FX regression coverage, but the FX menu offers only NONE, Chorus, Flanger, Phaser, Tremolo, and (FX1 only) Resonance Filter. Sidechain always refers to raw ADC input, never a processed signal; only Gate uses it now. Target memory and CPU with both EQs remain to be qualified. DSP3 slot and container contract: docs/spi-control.md.
