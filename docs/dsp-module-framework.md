# DSP module framework

Branch feature/dsp-module-framework from dev 0d772f8. Source implementation and focused host regressions passed; new CCES build/MAP/target timing and listening pending. For the subsequent paired STM32 integration and optional metering, see [SPI control](spi-control-v1.md).

## Signal and module contract

Fixed serial chain: signed Q1.23 ADC planes -> normalized stereo float32 -> static module table -> master/expression gain -> signed Q1.23 DAC. Buffers left/right are distinct, aligned, fixed CP100FX_AUDIO_BLOCK_FRAMES; nominal [-1,1) with float headroom between modules. No heap, runtime graph allocation or reordering. The current table registers one NAM module. It converts selected L/R input to dual mono when active. With no module changing the block (no model, OFF, warming or rejected/faulted NAM), the previous integer gain-only stereo path is used unchanged. No extra conversion when no module needs work. Wet scaling/truncation matches the old listening algorithm; dry monitor now uses the common float output stage and can differ by one LSB from old rounded integer monitor. Final saturation once per channel; generic output clip count is per channel sample, not the previous mono NAM clip counter.

dsp_chain.h defines descriptor: init and reset before DMA or future explicitly quiesced exclusive ownership, needs_process, in-place process and set_parameter (single-word foreground request). A module returning 0 or negative must leave its input block unchanged; a fault must latch itself unavailable, not produce partial output. Descriptor IDs and parameter IDs are internal, not shared SPI addresses. Audio ISR is the only runtime caller of process; foreground may update weights and rings only under exclusive ownership after the module stops. No locks or dynamic allocation in ISR. New modules must define their mono/stereo contract, resource use and fault/bypass policy, and be measured with the complete chain.

## NAM lifecycle

dsp_nam.c owns the folded ABI bridge, model state and diagnostic variables. Baked model is optional, copied into canonical staging and validated through the original loader; init/reset and 224 zero blocks occur before DMA and READY. Ordinary builds start without a model and accept [runtime N2P1 loading](control-architecture.md). Comparative profile has no chain NAM module.

Requests sampled at start of processing a block. Enable is distinct from dry monitor. A future resource manager must reserve NAM CPU before enabling (including WARMING), and release it only after OFF or a latched fault is acknowledged. State values: OFF=0, WARMING=1, FADING_IN=2, ACTIVE=3, FADING_OUT=4, FAULT=5. Status=2 means model prepared, not necessarily running. A startup-ready baked model starts ACTIVE, as in previous listening test. On disable, fade current selected mono output to stereo dry over four 32-frame blocks (128 samples, ~2.62 ms at DEV_BOARD), then OFF stops all inference. If reversed before OFF, reverse ramp without resetting history. On re-enable after OFF, run 224 live-input blocks (~146.8 ms) while output stays stereo dry, then fade in over four blocks. Feed-forward finite receptive field (~6347 samples) is shorter than 7168 samples, so stale history is replaced; no raw reset or long prewarm in foreground with DMA active. Model replacement waits for OFF or FAULT before changing banks. Cancel during warmup immediately stops inference, next request restarts full warmup. Faults (nonfinite output/MODE1 mismatch/wrong nonzero block length within chain capacity) latch status and use dry path, no automatic retry. A fault may cause abrupt fallback; fade is for normal enable/disable. Monitor and input selection preserve previous bench controls and are not ramped separately.

## APIs and CCES

cp100fx_dsp_set_parameter(CP100FX_DSP_MODULE_NAM, CP100FX_DSP_PARAM_ENABLE, 0/1) publishes request; return 1 means accepted request, not active acknowledgement. MONITOR and INPUT accept 0/1. Outside an SPI update, bench tests can use debugger variables (writes are single aligned words, no API calls required).

- cp100fx_nam_audio_enable_request: 0 hard bypass, 1 enabled. Wait for state acknowledgement.
- cp100fx_nam_audio_state: lifecycle above; cp100fx_nam_audio_warm_remaining: number of live blocks remaining.
- cp100fx_nam_audio_bypass: dry monitor, not CPU bypass; input_channel 0 left/1 right.
- cp100fx_nam_audio_status, crc, blocks, mode1_before/after unchanged diagnostic meanings; blocks count actual successful runtime kernel calls including warming/fades/monitor, not startup zero prewarm.
- cp100fx_dsp_output_clips replaces cp100fx_nam_audio_clips; counts both output channels. cp100fx_dsp_output_invalid counts NaN at final quantizer. Kernel NaN is caught before output, reflected in NAM status.
- cp100fx_audio_perf unchanged. Reset measurement epoch via cp100fx_audio_perf_reset_request=1 after state settles, to separately measure OFF, ACTIVE and transitions.

Generate fixture as in [audio-isr](nam/audio-isr.md); set CP100FX_NAM_AUDIO_TEST=1 in Release C only. Checked-in .cproject stays default off, no fixture required. Test default gain-only build as well. Keep one audio ISR and do not call reset/prepare from debugger while running.

## Acceptance

1. Build normal Release without local header; verify exact gain-only and no NAM calls despite enable request. Build opt-in Release with fixture CRC E9506891; check MAP and compare wet sound/levels, MODE1 and performance with prior verified 230444 cycles max.
2. While running, set enable_request=0, observe FADING_OUT then OFF, blocks stops increasing while audio_perf.blocks grows. Reset stats and capture OFF epoch. Re-enable, WARMING -> FADING_IN -> ACTIVE, blocks grows, no new raw reset, dry -> wet without abrupt normal switching. Repeat/cancel/reverse; test monitor and both inputs. Debugger halts may affect DMA; measure uninterrupted epochs.
3. Capture peak whole measured handler during transitions and stable wet; all deadline/DMA/MODE1 indicators zero. Budget 262144, aim <=235929 with dispatcher reserve. Existing numbers are historical, not new framework results. Recheck MAP including 64-word stereo scratch and module table.
4. Host test_dsp_chain / test_dsp_chain_off use actual chain/module with stub ASM/loader; verify routing, lifecycle, request reversal, warm cancellation, clipping, NaN and MODE1 fault latches, no calls without model. Both focused host tests passed with GCC -O2/-Wall/-Wextra/-Werror/-pedantic and UBSan -O1 on copies of the ten source/dependency files verified against Git blob hashes at a73a5c3. Full repository host suite not run. Run make test and sanitize-ubsan for the complete suite; these tests do not certify raw NAM history flushing or hardware timing; target comparison required.

No STM32 changes, no dynamic model transport, no resource-admission manager or additional effects in this milestone.

## Legacy FX migration

Owner goal: sonic recreation and justified improvements, not bit-exact parity. [Integration](legacy-fx-integration.md) based on framework; [legacy ISR routing](legacy-audio-isr.md). Gate and compact PRE/POST opt-in target candidates, extended FX graph host-only until memory/CCES/real-time qualification. Default/NAM/STM32 unchanged. All new effect control snapshots prepared in foreground, type/large state changes only after OFF acknowledgement; do not activate unqualified extended graph on target. Preset ABI, tails/admission, target FIR and listening remain open. Old research source/evidence pinned at `a3fd07bc668996d52eee7be0fbe5ac38550f416f`.

## Nominal DSP timing and spatial transitions

Owner: all sound algorithm design calculations nominal 48000 Hz / 24000 Hz; DEV_BOARD actual 48828.125 Hz intentionally stricter deadline, direct DSP cycle/performance telemetry remains actual. Delay Time only fixed-head crossfade; no swept read position. Live spatial host implementation: tail drain, 20ms time crossfade, smooth controls, two-bank structural transition; at most two states, target allocation/admission still open. See docs/legacy-fx-integration.md. Preset transaction next.

## Atomic preset parameter transactions

Internal bounded batch API cp100fx_dsp_preset_submit, foreground validation/preparation, single READY publication, start-of-complete-block commit, end-of-block applied acknowledgement. No partial publications on failed preparation; affected fault before commit rejects and foreground cancels. Loaded NAM/IR resources only; active PRE/POST/PA type replacement currently requires OFF, spatial bank admission required. Full preset resource loader/STM32 protocol not yet implemented. [Contract](dsp-preset-transaction.md).

Host resource extension: staged inactive Cabinet IR token commits at the same preset block boundary, shared input history and 128-frame FIR-output crossfade; live PRE/POST type selection via inactive state bank in extended host only. Old bank ownership enforced until fade ends. Compact target OFF-only and single-state unchanged. NAM model replacement and target FIRA admission remain open. See docs/dsp-preset-transaction.md.

Target preparation: packed RV default geometry + union with common network reduces large float rings per bank 752720→241664 words, two banks ~1.84 MiB. No automatic 120s cutoff: natural tails retained until quiet or explicit Tails Off, including high feedback. [Target admission](fx-target-admission.md); CCES/MAP, SDRAM hot access, FIRA/IIRA and actual target timing remain unqualified.
