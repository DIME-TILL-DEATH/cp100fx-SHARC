> **Historical design experiment, not implemented in dev.** The owner rejected the integration branch. APIs, global barriers, bank policies and tests described below belong only to that discarded experiment. Preserve ideas for future review; do not copy code or treat this as the framework contract. Current library is independent; current target budgets must be remeasured.

# Atomic DSP preset parameter transaction

Owner 2026-12-26: configuration commits at an audio block boundary; all DSP calculations use nominal 48000 Hz (24000 Hz half-rate). DEV_BOARD physical deadline and direct telemetry use actual clock. This is the first **parameter transaction** layer, not a model/IR transport or complete preset storage manager.

## API (internal, no STM32 wire ABI)

```c
const cp100fx_dsp_preset_param changes[] = {
    {CP100FX_DSP_MODULE_GATE, CP100FX_DSP_PARAM_ENABLE, 1},
    {CP100FX_DSP_MODULE_FX_PRE, CP100FX_FX_PARAM_TYPE, CP100FX_FX_EQ},
    {CP100FX_DSP_MODULE_FX_PRE, CP100FX_FX_SLOT_PARAM(CP100FX_FX_EQ,0), 20},
    {CP100FX_DSP_MODULE_FX_PRE, CP100FX_DSP_PARAM_ENABLE, 1}
};
int accepted = cp100fx_dsp_preset_submit(id,changes,sizeof changes/sizeof changes[0]);
```

Nonzero caller-supplied generation id, 1..256 unique (module,param) changes; single foreground writer, one outstanding bundle. Return 1 means entire batch prepared and READY, not yet applied. pending() returns READY id; applied() changes after the complete commit block has rendered; rejected() reports deferred rejection (e.g. resource fault before commit). busy() stays true through cancellation until foreground service restores staging. Return 0 means no publication; retry a resource-busy request later. IDs are caller-defined, not monotonic counters. Direct single-parameter requests and cabinet replacement/model acquisition blocked while busy. No locks, allocations, large copies or coefficient design in ISR.

## Phases and ownership

1. Inspect registered module control views; require clean applied/raw equality and no prior unacknowledged publication (including unrelated FX, conservative). Validate all parameters and module/resource readiness before mutating requests. Reject duplicates/unknowns/invalid values. No active graph mutation in preflight. Existing request setters retained.
2. Raise global barrier before writing raw controls. Backup old raw values and requested enables; apply type/controls before ENABLE regardless of list order. Foreground services prepare normal module snapshots (including free spatial bank if needed). No ISR consumes any of those snapshots while barrier is raised; old active configuration keeps rendering. If preparation incomplete, cancel all unconsumed publications, restore raw/applied and repair inactive state. For OFF-only type preparation, discarded dormant histories may be reset; active histories untouched.
3. Publish one READY id last. At beginning of next valid 32-frame audio block, check affected module fault states and requested NAM availability. On rejection keep barrier raised, report id, foreground cancels. Otherwise apply bounded NAM request words (enable/monitor/input), release barrier, run original fixed graph. Every module consumes its complete snapshot in that same block; modules retain their normal ramps/warmup/tail behavior. On block end publish applied id. Partial-size test calls do not consume READY. Runtime DSP faults after commit remain ordinary module faults, not retroactive preset rollback.
4. Foreground resumes ordinary requests after acknowledgement. A rejected or unfinished transaction does not start individual effects.

## Resource scope and remaining work

- Works for already admitted controls and enables, including live scalar controls and a spatial type/geometry change when a free bank is available. Compact target PRE/POST and host PA type switches require acknowledged OFF. Extended host PRE/POST can switch while active using two independently prepared states and 128-frame crossfade. Host Cabinet can stage an inactive IR and select its token within a bundle, including initial enable; NAM must have a valid loaded model before enable. Structural request during retiring spatial bank rejected conservatively for batch admission, even if some scalar changes alone could fit. Use an explicit staged transition to free incompatible resources before retry. A bundle can now include a prepared host IR; replacing live NAM weights is **not** atomic yet. Do not overwrite live NAM resources in order to call it atomic.
- Future preset manager must own SDRAM preset storage, inactive resource staging, validation/CRC, resource admission and fade/transition policy for single active NAM bank, FIRA bank ownership, and STM32 PREPARE/READY/COMMIT/ACK. Master/expression, SPI and other direct debugger writes are not part of this internal bundle. Parameter configuration atomicity is not instantaneous audio convergence; NAM warmup and spatial tails still run.
- Single-core non-nested ISR + aligned volatile publication is the framework contract. Check generated CCES ordering, MAP and actual realtime cycles on target. Default graph remains unchanged. Extended spatial two-bank implementation remains host-only. No target admission or sonic equivalence inferred from host tests.

## Host regression

Test `tests/fx/test_fx_chain.c`: no-model NAM enable rejected, valid NAM monitor request held until complete block, partial-size call does not commit, invalid mixed bundle rejected before applying any controls, Gate+PRE+NAM bundle begins together, duplicate outstanding submission rejected, forced resource fault between READY/COMMIT cancels both FX disables and leaves old active configuration. Existing tests for all profiles and sanitizers remain in workflow. Verify actual CI result before claiming PASS.

## Host resource bank extension

`cp100fx_fx_cabinet_stage(taps,count)` copies finite 1..8192 taps into the inactive bank and returns a nonzero token; it does not select or enable the new IR. `CP100FX_FX_PARAM_IR_TOKEN` selects that token in a normal request or a preset bundle. Both filters read the same continuously maintained 8192-sample stereo input history. At commit the outputs crossfade over 128 frames; old taps cannot be overwritten until transition completes. Staging a newer IR invalidates the previous inactive token, and a stale token is rejected. Exclusive chain init invalidates all prior tokens and preserves the serial to avoid reuse (until integer wrap). Initial IR+enable in one bundle is valid. Existing stopped-DMA load remains for simple tests. FIRA not implemented here.

Extended host PRE/POST uses two state banks per slot, prepares the inactive state outside ISR and crossfades old/new algorithms for 128 frames at commit. A third type change is rejected until the old state is free. Compact gate+slots build retains one state per slot and OFF-only type changes; no unmeasured extra target processing. These host banks are not an admission guarantee for A2 Full. PA bank and NAM model replacement still require OFF/exclusive handoff; complete storage/STM32 protocol is separate.

## Latest verified host milestone

Host qualification of `3b2ce7a`: [run 51948473624](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/actions/runs/51948473624), job 160614748939, all four profiles PASS normally and under ASan/UBSan; existing NAM lifecycle tests PASS. Packed Reverb validates all128 sizes, max223948 packed words, 969164-byte host legacy_rv_port; 5 geometries x40000 ticks x2 outputs (400000 exact dense-oracle comparisons per build), matching final state cursors/history. All seven RV modes nonzero wet impulses. Delay fixed-head crossfade/queued time, Delay and RV tails after bypass, re-enable with history, retiring-bank release, atomic READY/reject/commit, inactive IR token and active host slot transitions verified. No target build, measured cycles, FIRA/IIRA, full NAM/IR preset transport or listening qualification. All sound calculations remain nominal 48/24 kHz, actual hardware telemetry unchanged.
