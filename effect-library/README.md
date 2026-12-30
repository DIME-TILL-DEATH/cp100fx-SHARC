# Standalone CP100FX effect library

**Canonical scope:** algorithms not yet integrated into the production DSP framework. This root directory has no CCES, Audio ISR, SPORT/DMA, NAM, SPI, preset or framework dependency. Integrated EQ, Master EQ, Chorus, Flanger, Phaser, Tremolo, Resonance Filter and Noise Gate now live only as native production modules (with frozen host-only references). Do not develop their production implementation here. See [production FX modules](../docs/fx-modules.md).

## Module interface and ownership

Each effect has its own `fx_<name>.h/.c`, typed instance and independent `init/reset/set/process` API. Example:

```c
#include "fx_compressor.h"
static fx_compressor comp;
fx_compressor_init(&comp);
fx_compressor_set(&comp, FX_ENABLE, 1);
fx_compressor_process(&comp, (fx_block){left, right, frames});
```

All calculation is nominal **48 kHz**, half-rate spatial cores 24 kHz. No board configuration is imported. DEV_BOARD actually runs 48828.125 Hz; stricter actual ISR deadline and telemetry belong to the separate hardware project.

- State, histories, parameters, LFO phase, cursors, bypass and transitions are **owned by the supplied instance**. No singleton, heap allocation, mutable global table, module IDs, dispatch registry, peer calls, shared resource bank or retained audio pointer. Each module links independently with only its private kernels and optional common stateless math/filter helpers and immutable tables.
- `fx_block` is just two distinct nonoverlapping normalized float32 planes and a frame count. No 32-frame restriction. In-place processing; input must be finite. Return 1 processed, 0 fully idle/dry, -1 invalid block. No graph-level fault fallback or concurrency mechanism here.
- `init` establishes defaults and bypass. `reset` clears history while preserving controls and requested enable. `set` returns 1 accepted or 0 invalid/unavailable. Caller serializes init/reset/set/process for one instance; large reset/preparation and coefficient design outside realtime process. Separate instances can run independently. No claim that set is lock-free concurrent with process.
- Ordinary bypass ramp 128 frames; parameter changes for compact effects apply when the caller sets them (no global preset transaction or universal coefficient smoothing). No automatic slot or chain order. Mono-fed spatial wet uses (L+R)/2 while dry remains stereo; Compressor uses a linked stereo detector.
- Shared code limited to pure math, per-instance operations and read-only tables. `kernels/` contains implementation details, not a second API to use in new code. Historical route latches, pre/post flags, time mailbox and diagnostic old-overwrite Delay entry removed.

## Remaining nine independent effects and controls

| Module | Local parameter positions / special control |
|---|---|
| Compressor | 0..4 |
| Preamp | 0,1,3..5 |
| Power Amp | 0 master,2 level, FX_TYPE 0..22 (8 Flat); bank selection while off |
| Presence | 0 |
| Cabinet | 0 volume, explicit stage/commit IR |
| Delay | 0..10, FX_TIME_MS 1..2730, FX_TAILS |
| Early Reflections | 0 mix,1 size, FX_TAILS |
| Reverb | 0..9, type1 value0..6, FX_TAILS |
| Output | soft clip, enable only |

All support FX_ENABLE (0/1). Local positions mostly original wire values 0..127 but **not a wire protocol**; invalid ranges rejected. No assumed global preset format.

## Independent time and FIR resources

Delay: fixed 65536-word forward ring; time/second tap offset change uses 480-half-tick (20 ms) linear crossfade of fixed configurations, latest pending time retained; no swept delay read head. LFO modulation is intentionally separate. Feedback capped .999 and corrected HPF→LPF, smooth scalar controls. Reverse uses original segmented core; mode or reverse geometry change uses a separate voice, retires old one without sweeping. ER owns its own tap network and 64-tap return FIR, no Delay input or routing dependency. Reverb owns its own packed Default network (225280 words reserved, max legal 223948) overlaid with common-mode core plus predelay; all seven types. Scalar time-effect controls smooth in local instance.

Each time effect has two **local** voices for structural changes, not a shared spatial slot or global memory union. Prepare new voice in serialized setter; old voice drains (or ramps out), new voice fades in. Third simultaneous structural request returns 0 until previous tail frees, caller may retry. Tails default on: input fades down, dry returns to unity, tail retained until -90 dBFS quiet for 3s DL/ER or 9s RV; no hard time cap. Explicit Tails Off releases old voice. Re-enable during tail preserves history; from idle resets it outside process. Memory may be reduced later after per-effect target qualification; no target allocation decided here.

Cabinet: causal host FIR reference up to8192 samples, two local coefficient banks with one stereo input history. `stage` validates/copies inactive bank; `commit` selects it and crossfades over128 frames if active. Stage rejected during transition. No NAM, FIRA, preset tokens or transport dependencies. PA has its own FIR state and original immutable bank data; does not call Cabinet.

## Build and verification

`make -C effect-library test` builds an archive and **9 separate executables**; each links exactly one effect and its own kernels/common utilities, not the other effects or firmware. Tests interleave three distinct instances, compare different block partitioning exactly, check finite output and bypass; special tests cover time tails and geometry transitions, fixed Delay head crossfade, Reverb modes and packed geometry, Cabinet IR8192 / crossfade. Ordinary objects audited with nm for writable static data. `make ... sanitize` repeats with ASan/UBSan. CI status must be checked before claiming successful result.

Not qualified yet: CCES, target memory and realtime cycles, FIRA/IIRA, audio listening, full control corner coverage. The nine remaining algorithms need explicit owner authorization for integration. Cabinet is the independent FIR8192 CPU reference; the distinct production IR4096/FIRA module remains in source/modules/ir.

## Verified independent build

Verified host result: commit `163a2fc`, [CI run 51950842064](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/actions/runs/51950842064), job 160622162974. All 17 effects independently linked and passed instance isolation, exact block partition invariance, bypass and specialized regressions in both normal and ASan/UBSan builds. Ordinary object nm audit found no writable static data. No target build or listening qualification. That result refers to the previous 17-effect library, not the current nine-effect set. Current production module tests are under `sharc-cces/tests/fx` and `sharc-cces/tests/run_control.sh`.
