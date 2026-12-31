# Standalone CP100FX effect library

**Canonical scope:** effect algorithms only, independent of production DSP processing. This directory remains in the repository root. Selected sources are now linked into CCES for explicitly authorized context-based EQ/modulation framework adapters; the library itself has no dependency on CCES, Audio ISR, SPORT/DMA, NAM, SPI, preset or module framework. Library squashed into dev in `09b2548`. Technical findings are in [docs/legacy_firmware](../docs/legacy_firmware/README.md). Historical research code/tests and the rejected integration experiment are not development bases or dependencies and are not to be archived. `feature/dsp-module-framework` remains separate. Only reviewed algorithmic portions were extracted, no graph, slots, transaction manager or ISR code carried over.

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
- `init` establishes defaults and bypass. `reset` clears history while preserving controls and requested enable. `set` returns 1 accepted or 0 invalid/unavailable. Caller serializes init/reset/set/process for one instance; large reset/preparation and coefficient design outside realtime process. Separate instances can run independently. No claim that set is lock-free concurrent with process. EQ, Master EQ, Chorus, Flanger, Phaser, Tremolo and Resonance Filter now expose control-only get/prepare/apply functions in addition to the original serialized API. Firmware adapters use caller-owned contexts, prepare inactive snapshots and apply them at block boundaries; no histories are copied or reset. These seven effects also expose `fx_<name>_mono_*` with the same control preparation and one-plane `process(s, left, frames)` API. Mono follows the L output of the stereo algorithm on equal inputs, but computes only one channel; Chorus keeps its single shared wet ring, and Tremolo's stereo setting has no effect on mono L. Fixed FX1 (mono) and FX2 (stereo) positions are initially empty and have no fixed effect type or per-effect build flag. FL/PH coefficients are calculated once for both channels. The selected kernels use logical control types (fx_u8/fx_i8/fx_u16) portable to word-addressed SHARC; these are not packed wire types.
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
| ReverbClassic | 0..9, type 0 (Default), FX_TAILS |
| ReverbSpatial | 0..9, types 1 Hall / 2 Room / 3 Plate, FX_TAILS |
| ReverbNonLinear | 0..9, types 5 Gated / 6 Reverse, FX_TAILS |
| ReverbLegacySpring | 0..9, type 4, FX_TAILS |
| ReverbSpringParametric | Mix/Decay/Dwell/Tone/Drip/Tail, mono L excitation |
| ReverbSpringHybrid | Same controls plus Type, one caller-bound mono 24k IR (1..2048 taps) |
| Output | soft clip, enable only |

All support FX_ENABLE (0/1). Local positions mostly original wire values 0..127 but **not a wire protocol**; invalid ranges rejected. No assumed global preset format.

## Independent time and FIR resources

Delay: fixed 65536-word forward ring; time/second tap offset change uses 480-half-tick (20 ms) linear crossfade of fixed configurations, latest pending time retained; no swept delay read head. LFO modulation is intentionally separate. Feedback capped .999 and corrected HPF→LPF, smooth scalar controls. Reverse uses original segmented core; mode or reverse geometry change uses a separate voice, retires old one without sweeping. ER owns its own tap network and 64-tap return FIR, no Delay input or routing dependency. Reverb is split into four independent legacy families and two independent Spring algorithms. See [Reverb architecture, results and integration limits](../docs/reverb.md). Scalar time-effect controls smooth in local instance.

Delay/ER and the four legacy reverb families retain two **local** voices for applicable structural changes, not a shared spatial slot or global memory union. Legacy Classic/Spatial/NonLinear Size changes instead use wet fade, serialized foreground service and same-voice reset; LegacySpring Size smooths input gain. New Spring modules use a single voice, L-only excitation, and separate dry planes; their lifecycle and IR binding differ from legacy reverb (see the reverb document). Prepare new voice in serialized setter; old voice drains (or ramps out), new voice fades in. Third simultaneous structural request returns 0 until previous tail frees, caller may retry. Tails default on: input fades down, dry returns to unity, legacy tail retained until -90 dBFS quiet for 3s DL/ER or 9s RV; no hard time cap in these legacy effects. New Spring has its own 0.5s quiet criterion and 12s cap. Explicit Tails Off releases old voice. Re-enable during tail preserves history; from idle resets it outside process. Memory may be reduced later after per-effect target qualification; no target allocation decided here.

Cabinet: causal host FIR reference up to8192 samples, two local coefficient banks with one stereo input history. `stage` validates/copies inactive bank; `commit` selects it and crossfades over128 frames if active. Stage rejected during transition. No NAM, FIRA, preset tokens or transport dependencies. PA has its own FIR state and original immutable bank data; does not call Cabinet.

## Build and verification

`make -C effect-library test` builds an archive and **22 independent effect executables**, plus focused reverb/Spring oracle, geometry, Size, FIR, lifecycle, SRC and measured-bank tests; each links exactly one effect and its own kernels/common utilities, not the other effects or firmware. Tests interleave three distinct instances, compare different block partitioning exactly, check finite output and bypass; special tests cover time tails and geometry transitions, fixed Delay head crossfade, Reverb modes and packed geometry, Chorus modes and Cabinet IR8192 / crossfade. Ordinary objects audited with nm for writable static data. `make ... sanitize` repeats with ASan/UBSan. CI status must be checked before claiming successful result.

Qualification is per effect: see the dedicated [Reverb document](../docs/reverb.md) for standalone Spring target evidence and remaining limits. Full-chain CCES memory/timing, FIRA/IIRA, audio listening and control corner coverage still require acceptance. Seven mono/stereo context adapter pairs, internal runtime assignment and dynamic SRAM ownership are integrated in dev; EQ/FX slots start empty and DSP3 maps the existing APIs. Target acceptance and CPU admission remain pending. Other effects are still independent and need separate owner authorization for integration.

## Verified independent build

Verified host result: commit `163a2fc`, [CI run 51950842064](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/actions/runs/51950842064), job 160622162974. All 17 effects independently linked and passed instance isolation, exact block partition invariance, bypass and specialized regressions in both normal and ASan/UBSan builds. Ordinary object nm audit found no writable static data. No target build or listening qualification. That historical comparison with dev `0d772f8` covered only the independent library; current dev also integrates the selected adapters. Source-branch CI is historical. [CI dev run 51956459558](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/actions/runs/51956459558) at `d261f4d` completed SUCCESS; host only.

A2-Full integration: dedicated EQ1 mono and EQ2 stereo use the existing adapters and pool; Resonance Filter is only admitted in mono FX1. The standalone stereo implementation remains a regression oracle. RV is reserved, not linked to CCES.

Reverb-specific commands from repository root: `make -C effect-library test-reverb`, `make -C effect-library test-spring`, `make -C effect-library test-spring-ir`. [Standalone target benchmark](experiments/spring/target-bench/README.md) and [offline Listening Lab](tools/spring-listen/README.md) remain reusable tools, not firmware dependencies. All reverb research and performance results are maintained only in [docs/reverb.md](../docs/reverb.md). RV remains reserved in CCES.
