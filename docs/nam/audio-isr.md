# Folded A2-Full: audio listening test and persistent ISR measurements

Branch feature/nam-audio-isr starts from dev e4edee4 (PR #7). Owner confirmed initial Release target audio run (ac38b38), good audible NAM and measured handler below budget. Long warm-restart audio run passed all measured DMA/deadline indicators; [Release MAP verified](production-memory.md). No changes to STM32, SPORT/PCG/SRU routing, DMA buffer geometry, sample rate or shared SPI protocol.

## Local baked model

The user-provided NAMs.zip contains five SlimmableContainer NAM 0.7.0 models, all with 3-channel/1871-weight Lite (max_value=0.5) and 8-channel/12146-weight Full (max_value=1) submodels. Selected **Full Rig Peavey 5150 No boost Mesa OS SM57 - jp_is_out_of_tune.nam**, modeled_by jpisoutoftune, metadata gear_type amp_cab, t3k_id 418392. Select Full explicitly; no dynamic slimming. The capture includes amp/cab, so do not add another cab IR for this test. Original 48000 Hz; DEV_BOARD runs 48828.125 Hz (1.7253% higher); no resampler or level calibration applied. Nominal input Q1.23 normalized to [-1,1); output uses existing master/expression volume.

Original file SHA256 e398b5a35e441b42297697ee4c4abab0a179c3f91732ab0c835ab94bf9014c35. Full Core CRC32 DED75867; N2P1 CRC32 E9506891, 12639 words (50556 octets). Archive/weights are not redistributed in Git (third-party model). The generator uses the existing strict converter and canonical packer, with no external dependencies. From repository root in PowerShell:

```powershell
python sharc-cces/tests/nam/prepare_audio.py "C:\path\to\NAMs.zip"
```

Or supply a local compatible .nam or ZIP member via --member. The ignored output is sharc-cces/source/nam/pipeline/nam_audio_fixture.h. The generated header is a compile-time initialized N2P1 array, not a model loaded from PC at runtime. Expected CRC E9506891 for the selected archive member. The local image was constructed from the supplied model with the same packing algorithm and checked for size/CRC/non-overlap; canonical generator must agree.

## Build and startup

**Opt-in:** manually set CP100FX_NAM_AUDIO_TEST=1 for C Compiler in Release, not ASM. All checked-in configurations default to gain-only and do not require a fixture. ASM uses folded-only path. The listening flag requires DEV_BOARD, 32 frames, no comparison profile. Generate the header first, refresh, clean, build Release, check MAP then load Release DXE. No SDRAM needed: internal staging 12789 words, baked const 12639 words in existing nam_test_init -> mem_block2_pm32_rest, leaving 5804 words in that region, verified in [Release MAP](production-memory.md). Audio float buffers and diagnostics are in Block 1. No external CRT initialization. The historical trained profile retains its own independent flags and data.

main initializes platform and memory, copies the canonical baked image into staging, checks header CRC and loader validity, prepares folded once, resets, processes 224 x 32 zero samples before DMA (7168 > receptive field 6347). READY remains high with the codec in reset. Master and expression start at 127. Then starts DMA, waits 64 audio blocks and arms SPI before asserting READY low. The paired STM32 checks INFO and writes MASTER.PARAMS before codec startup. No active model mutation after starting SPORT. If load/prewarm fails, fall back to existing gain-only path; verify status before attributing sound to NAM.

In the callback, select left ADC by default (right via cp100fx_nam_audio_input_channel=1). Convert 24-bit to float, process one mono NAM per block, apply master/expression gain, saturate to signed 24-bit, send dual mono to both DAC channels. No second NAM instance: stereo inference would exceed the existing budget. Dry monitor (cp100fx_nam_audio_bypass=1) uses the same selected input on both outputs, with the common float output stage in the framework (the historical pre-framework test used rounded integer gain); NAM still runs and maintains history. For a no-NAM baseline with the framework, request hard OFF and wait for state=0, or build Release with CP100FX_NAM_AUDIO_TEST=0; Debug or SDRAM can be used for basic sound but are not an apples-to-apples timing baseline. Fault fallback is original stereo gain-only. Start with low analog volume. There is no runtime STM32 command or preset selection yet.

## Debugger variables

The results below are from pre-framework ac38b38. Current module controls and output clip counter are defined in [DSP module framework](../dsp-module-framework.md); old cp100fx_nam_audio_clips is replaced by cp100fx_dsp_output_clips (per channel). Dry monitor remains distinct from hard disable.

| Symbol | Meaning |
|---|---|
| cp100fx_nam_audio_status | 2 ready, 1 loading/prewarm, 0 no model loaded (normal non-test build), -1 no staging, -2 fixture CRC field mismatch, -3 NaN/Inf, -4 MODE1 mismatch, -5 wrong frame count, -11..-19 loader failure |
| cp100fx_nam_audio_crc | N2P1 CRC, expected 0xE9506891 |
| cp100fx_nam_audio_blocks | Successful ISR NAM blocks (excludes startup prewarm) |
| cp100fx_nam_audio_mode1_before/after | Last ASM call MODE1, equality required |
| cp100fx_dsp_output_clips | Current framework: clipped output channel samples; historical reports used mono cp100fx_nam_audio_clips |
| cp100fx_nam_audio_bypass | 0 wet (default), 1 dry monitor; still computes |
| cp100fx_nam_audio_input_channel | 0 left (default), 1 right |

If JTAG halt affects DMA, restart from reset for acceptance measurements. Do not infer steady-state operation from a debugger-paused sequence.

## Permanent audio load instrumentation

Always on in normal builds, independent of NAM. cp100fx_audio_perf_t is version 1. Single writer (SPORT3 handler), coherent foreground snapshot via cp100fx_audio_perf_snapshot(&out): 1 success, 0 retry on next polling iteration. The odd/even sequence guards a multiword read, no extra ISR or interrupt mask. cp100fx_audio_perf_request_reset() (or debugger set cp100fx_audio_perf_reset_request=1) clears the measurement epoch at the next block boundary without resetting model, audio_blocks or DMA. Counters wrap uint32, peak until reset; no unbounded running sum or per-block division. Future STM32 telemetry/UI should consume snapshot in foreground, not add SPI work to ISR. No shared protocol or UI implemented yet.

| Field in cp100fx_audio_perf | Meaning |
|---|---|
| version, sequence | Layout version and snapshot validity (even when complete) |
| core_hz, budget_cycles | From startup PMCTL PLL multiplier/dividers and PCG LRCK_DIV, 0 budget if not driving LRCK or invalid PLL |
| blocks, min_cycles, last_cycles, max_cycles | Measured C handler body, includes unpack, all module processing, output pack, MODE1/DMA observation |
| avg_256_cycles, window_max_cycles, windows | Last completed 256-block window (~167.77 ms at DEV_BOARD), floor average, window peak; valid when windows>0 |
| last_handler_cycles, max_handler_cycles | Later timestamp near return, also includes the statistics publisher; use max_handler_cycles for conservative measured body cost |
| over_budget, handler_over_budget | Measured body/near-return duration >= cycle budget |
| last_period_cycles, max_period_cycles | Between handler-entry timestamps (unsigned wrap) |
| late_entry, repeated_half | Entry spacing >1.5 budgets; consecutive same completed half; indicators, not exact lost-block counts |
| rx_reused, tx_active_at_pack, tx_active_after_pack | DMA index samples indicate buffer ownership conflict; verify boundary/phase on actual hardware, not exact underrun counts |
| entry_mode1, exit_mode1, mode1_failures | C ISR MODE1 observations, compare each block |

EMUCLK starts at the first C statement and stops near the end. Compiler function prologue/epilogue, ADI dispatcher entry/exit, final publication stores and hardware interrupt latency are outside the measured interval. The entry period and pointer checks help detect lost/deferred audio but do not measure dispatcher absolute cost. For exact vector-to-RTI measurement inspect linked dispatcher or use independent hardware timing. Do not label unused cycles as available to other modules without margin. Under single audio-ISR policy, keep masking inside ASM; no nested inference. The low-priority LED timer may be deferred, other control polls.

At 400 MHz on DEV_BOARD: budget=262144 cycles, 8192/sample, 655.36 us. Load (%)=100*max_handler_cycles/budget_cycles; headroom cycles=budget-max_handler_cycles; microseconds=cycles/(core_hz/1e6). To preserve >=10% budget, near-return handler <=235929 cycles including new modules, and still reserve dispatcher overhead. The measured old comparative folded max 227805 leaves 8124 cycles to reach this 10% target, but the new folded-only binary and DMA path must be measured, not assumed. Report lifetime peak and last window, plus nonzero fault counters. Additional effect cost should be measured in the full path, not added blindly to isolated cycle counts.

## Acceptance

1. Enable the optional listening define, generate fixture, build Release; recheck MAP if code or layout changes. Use the [paired STM32 firmware](../sharc-dsp.md).
2. Run with low analog volume, verify status=2, CRC, blocks grow, MODE1 before/after equal, both outputs audible, compare dry monitor. Test quiet, chords, transients, and silence.
3. Run several minutes without breakpoints. Capture full cp100fx_audio_perf, NAM counters, MAP. Expected core_hz=400000000 and budget_cycles=262144. Require zero sustained deadline/ownership indicators and mode1 failures, peak below budget with margin; distinguish initial DMA phase observations from repeated errors. If counters nonzero, inspect phase and linked dispatcher before modifying kernel.
4. Repeat same optimized Release without NAM define for real gain-only baseline. Use snapshot/reset from foreground in later control integration; do not read external SDRAM in ISR.
5. Remove the local listening define after testing; checked-in .cproject has it off. Preserve permanent instrumentation.

Host regression test_audio_perf covers PLL/budget, unsigned tick wrap, average/peak, over-budget, repeated half and late-entry, pathological sum protection. Local C arithmetic copy passed with GCC and UBSan; no full repo/CCES or hardware run was performed by the implementing agent; owner's hardware report follows. The owner's integrated hardware reports establish measured timing and observed DMA stability for the tested build; the independent gain-only baseline has not been reported.

## First audible run (25 Dec 2026, ac38b38)

Owner reported good sound, CRC E9506891, status 2, 44713 blocks, no clipping, no MODE1 or measured deadline failures. Near-return maximum 230444 cycles/block (87.9074%, 31700 spare). Each late_entry/repeated_half/rx_reused/tx_active_at_pack/tx_active_after_pack counter = 1, max period 440037 cycles. Cause unknown; not reproduced during the long warm-restart run. Keep 230444 as the conservative measured peak, not WCET. Full first report: [pinned pre-cleanup document](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/blob/2cb873db506e95479b39e370740369cdf639d23b/docs/nam/audio-isr.md#first-real-audio-target-result-owner-25-dec-2026-ac38b38).

## Long warm-restart target run (owner, 25 Dec 2026)

Owner reports approximately ten minutes of operation after a warm restart with internal staging (no board power cycle). Counter-derived nominal audio duration is 737.7689 s (12 min 17.77 s) at 48828.125 Hz; report both. Same baked N2P1 CRC 0xE9506891, status=2, NAM blocks=1125746, clips=0, MODE1 before/after=0x01011800. No intervening executable changes after ac38b38; 33b496a was documentation only.

| cp100fx_audio_perf v1 field | Observed |
|---|---:|
| sequence | 2251492 |
| core_hz | 400000000 |
| budget_cycles | 262144 |
| blocks | 1125746 |
| last_cycles | 230288 |
| min_cycles | 230285 |
| max_cycles | 230302 |
| avg_256_cycles | 230294 |
| window_max_cycles | 230302 |
| windows | 4397 |
| last_handler_cycles | 230400 |
| max_handler_cycles | 230414 |
| handler_over_budget | 0 |
| last_period_cycles | 262142 |
| max_period_cycles | 262146 |
| over_budget | 0 |
| late_entry | 0 |
| repeated_half | 0 |
| rx_reused | 0 |
| tx_active_at_pack | 0 |
| tx_active_after_pack | 0 |
| entry_mode1 | 0x01011800 |
| exit_mode1 | 0x01011800 |
| mode1_failures | 0 |

36023872 mono NAM samples. Max near-return body 576.035 us = 7200.4375 cycles/sample, 87.8960% budget. Headroom 31730 cycles/block (79.325 us; 991.5625 cycles/sample). At 10% reserved total budget, additional measured work <=5515 cycles/block (172.34375 cycles/sample), less any untimed dispatcher/final publication costs. For planning use the conservative observed peak across both runs 230444 cycles/block, absolute headroom 31700, <=5485 additional cycles to 10% reserve, not a proven WCET. Max ISR entry period 262146 is 2 ticks above nominal; min period not recorded. Measured body range 17 ticks. Sequence equals 2*blocks, NAM and audio block counts agree. No measured deadline violations or DMA phase anomalies. Initial single event did not recur, its cause remains unknown.

**Standalone baked audio stability PASS for the tested configuration.** Warm restart verified with internal staging; does not qualify SDRAM warm restart, arbitrary models, or dynamic model activation. Preserve single ISR and current mask; no further nested ISR investigation required for this milestone. [Current Release MAP](production-memory.md) verified; explicit dry/wet or channel A/B and gain-only timing baseline remain unreported. Do not claim exact vector-to-RTI measurement or hardware proof of all register preservation. Next production milestone: safe STM32 transport and activation, preserving timing instrumentation; the temporary baked Release flag is removed from checked-in .cproject. No code change for this report.
