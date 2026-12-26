# Standalone CP100FX effect library

**Canonical scope:** effect algorithms only, independent of production DSP processing. This directory is deliberately outside `source/`; CCES project, Audio ISR, SPORT/DMA, NAM, SPI, preset and module framework are not modified or referenced. Library squashed into dev in `09b2548`. Research evidence is in [docs/legacy_firmware](../../docs/legacy_firmware/README.md); historical code snapshot `83708c7e3985472c26b3e45756255da2a439556c`. The previous `feature/legacy-dsp-modules` branch at `b85da08b42fc067045e4fd0ce348ce0380a0ab85` is a preserved integration experiment, **rejected integration experiment**, not an integration base and not intended for merge. `feature/dsp-module-framework` remains separate. Only reviewed algorithmic portions were extracted, no graph, slots, transaction manager or ISR code carried over.

## Module interface and ownership

Each effect has its own `fx_<name>.h/.c`, typed instance and independent `init/reset/set/process` API. Example:

```c
#include "fx_phaser.h"
static fx_phaser phaser; /* allocation belongs to caller */
fx_phaser_init(&phaser);
fx_phaser_set(&phaser, 0, 60);       /* effect-local mix */
fx_phaser_set(&phaser, FX_ENABLE, 1);
fx_phaser_process(&phaser, (fx_block){left, right, frames});
```

All calculation is nominal **48 kHz**, half-rate spatial cores 24 kHz. No board configuration is imported. DEV_BOARD actually runs 48828.125 Hz; stricter actual ISR deadline and telemetry belong to the separate hardware project.

- State, histories, parameters, LFO phase, cursors, bypass and transitions are **owned by the supplied instance**. No singleton, heap allocation, mutable global table, module IDs, dispatch registry, peer calls, shared resource bank or retained audio pointer. Each module links independently with only its private kernels and optional common stateless math/filter helpers and immutable tables.
- `fx_block` is just two distinct nonoverlapping normalized float32 planes and a frame count. No 32-frame restriction. In-place processing; input must be finite. Return 1 processed, 0 fully idle/dry, -1 invalid block. No graph-level fault fallback or concurrency mechanism here.
- `init` establishes defaults and bypass. `reset` clears history while preserving controls and requested enable. `set` returns 1 accepted or 0 invalid/unavailable. Caller serializes init/reset/set/process for one instance; large reset/preparation and coefficient design outside realtime process. Separate instances can run independently. No claim that set is lock-free concurrent with process. The future framework can prepare/commit at block boundaries without rewriting the algorithm API.
- Ordinary bypass ramp 128 frames; parameter changes for compact effects apply when the caller sets them (no global preset transaction or universal coefficient smoothing). No automatic slot or chain order. Mono-fed modulation/spatial wet uses (L+R)/2 while dry remains stereo; Gate/Compressor linked stereo detector; other filters have separate channel histories.
- Shared code limited to pure math, per-instance operations and read-only tables. `kernels/` contains implementation details, not a second API to use in new code. Historical route latches, pre/post flags, time mailbox and diagnostic old-overwrite Delay entry removed.

## Independent effects and controls

| Module | Local parameter positions / special control |
|---|---|
| Noise Gate | 0 threshold,1 attack,2 decay; corrected peak release/hysteresis and gain clamp |
| Compressor | 0..4 |
| Resonance Filter | 0..12, FX_TIME_MS (0=rate) |
| Chorus | 0..5, six types; deterministic MidSide Dub, independent dry |
| Flanger | 0..6 |
| Phaser | 0..6 |
| EQ | 0..6 gains/cuts,7..11 signed frequency offsets,12..16 signed Q offsets encoded as unsigned byte; no pre/post |
| Preamp | 0,1,3..5 |
| Power Amp | 0 master,2 level, FX_TYPE 0..22 (8 Flat); bank selection while off |
| Presence | 0 |
| Master EQ | 0..2 gains, FX_FREQUENCY_HZ |
| Tremolo | 0..3,6; FX_TIME_MS (0=rate); corrected Saw/Square/smoother |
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

`make -C sharc-cces/effect-library test` builds an archive and **17 separate executables**; each links exactly one effect and its own kernels/common utilities, not the other effects or firmware. Tests interleave three distinct instances, compare different block partitioning exactly, check finite output and bypass; special tests cover time tails and geometry transitions, fixed Delay head crossfade, Reverb modes and packed geometry, Chorus modes and Cabinet IR8192 / crossfade. Ordinary objects audited with nm for writable static data. `make ... sanitize` repeats with ASan/UBSan. CI status must be checked before claiming successful result.

Not qualified yet: CCES, target memory and realtime cycles, FIRA/IIRA, audio listening, full modulation/control corner coverage. No source changes to production; library is in dev, not integrated into framework. Library is the next development surface; actual integration is a separate future task requiring owner authorization.

## Verified independent build

Verified host result: commit `163a2fc`, [CI run 51950842064](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/actions/runs/51950842064), job 160622162974. All 17 effects independently linked and passed instance isolation, exact block partition invariance, bypass and specialized regressions in both normal and ASan/UBSan builds. Ordinary object nm audit found no writable static data. No target build or listening qualification. The comparison with dev `0d772f8` contains only the new library, its workflow, AGENTS.md and Handoff.md; no firmware source or CCES project edits. Source-branch CI is historical; rerun on dev.
