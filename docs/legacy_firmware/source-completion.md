# Stage 8A — modular source completion (MONO research reference)

> Historical MONO firmware research, not a current implementation guide. Old research source paths, scripts, build commands and test results below describe the original investigation only; those files are not retained in dev. Maintained code and runnable tests: [effect-library](../../sharc-cces/effect-library/README.md). Current decisions: [library-decisions.md](library-decisions.md). Numerical estimates are not target measurements.

Source recovery is now organized as a compiled C99 library, not header-only snippets. All original algorithm-family references from the previous Stage7U are retained; module-source completion is separate from target/ISR qualification. Pinned original: STM32 `Pangaea_CP100FX_1.ldr`, Git blob `8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6`. Pinned pre-split reference commit: `0ec5f8a4fa259ca672ca2a9cc020e571bac19b16`.

## Source layout

Every module has its own `.c/.h` in legacy_modules (historical reference; not retained in dev: `../../sharc-cces/source/legacy_modules/README.md`).

| Module | Header/source stem | Main entry points |
|---|---|---|
| Noise Gate | legacy_noise_gate | gate_reset, gate_set, gate_process |
| Compressor | legacy_compressor | compressor_init, compressor_set, compressor_process |
| Resonance Filter | legacy_resonance_filter | rf_set, rf_process_original |
| Flanger | legacy_flanger | flanger_port_set, flanger_port_tick |
| Phaser | legacy_phaser | phaser_port_set, phaser_port_tick |
| Chorus | legacy_chorus | chorus_set, chorus_tick |
| Tremolo | legacy_tremolo | tremolo_init, tremolo_set, tremolo_process |
| Parametric EQ / cuts | legacy_eq | eq_init, eq_set, eq_set_band, eq_pre, eq_post |
| Preamp | legacy_preamp | preamp_init, preamp_set, preamp_process |
| Power Amp | legacy_power_amp | amp_set, amp_route, amp_select_bank |
| Cabinet | legacy_cabinet | cab_set, cab_route, ir_pcm24, ir_direct_tick |
| Delay | legacy_delay | delay_port_set, delay_port_foreground, delay_port_return48, delay_port_dry |
| Early Reflections | legacy_early_reflections | er_port_set, er_port_capture, er_port_foreground, er_port_return48, er_port_mix |
| Reverb (all seven types) | legacy_reverb | rv_port_set, rv_port_capture, rv_port_foreground, rv_port_return48, time_rv_mix (shared) |
| Master EQ | legacy_master_eq | master_init, master_set, master_process |
| Presence | legacy_presence | presence_set, presence_process |
| Output | legacy_output | output_clip |
| Shared DSP | legacy_dsp_utils | first_order, peaking, shelf, df2, normalization, phase, ramps, make_lfo_tables |
| Shared time effects | legacy_time_common | time_fir, time_return, time_capture, send_sum, dry/mix/fade |
| Shared FIR exchange | legacy_fir_common | fir_exchange24 |
| Fixed PA data | legacy_amp_banks | amp_select_builtin, amp_banks |

All function names have the `legacy_` prefix. Caller owns state, buffers, valid initial controls and scheduling; there is no invented original startup preset or new generic product API. The old grouped headers remain compatibility includes via `legacy_modules.h`, but implementations are now external functions. New code should include only its specific module header. Do not mix old header-only snapshots with this library.

## What was moved and what is new

- Parsed all 21 previous reference headers into 295 top-level declarations, including 222 functions and three fixed arrays. Moved all 222 existing function bodies verbatim (removed only `static inline` storage specifier), and moved the three fixed tables to one definition each with extern declarations. Types and macros retained; sorted dependent declarations and checked header graph for cycles. No algorithm correction introduced by the split.
- Recovered startup LUT factory `legacy_make_lfo_tables` produces normalized sine0/1/2 and bipolar sine tables, 65536 words each, index offsets 0/21845/43690 and original float step 0x38C910A4. Standard sinf is an algebraic substitute; no original sine-library bit-equivalence claim. The earlier Delay LUT and Chorus sqrt window helpers remain available.
- `legacy_amp_banks.c` contains exact 22*1024 finite float32 coefficients (22528 words, 88 KiB binary table), extracted from initialized MONO DM B20D0..B78CF. C99 hexadecimal literals were round-trip checked for all words against actual pinned LDR. The new `legacy_amp_select_builtin` calls the verified selector; types2/3 scale all coefficients by1.5, type8 Flat leaves bank unchanged. Flat array layout avoids crossing row-array pointer boundaries. Reproducible generator:
  `node sharc-cces/tests/legacy/extract_amp_banks.mjs ../pangaea_cp100fx/src/application/Pangaea_CP100FX_1.ldr /tmp/legacy_amp_banks.c`.
  Generator verifies Git blob SHA-1, record boundaries, full data coverage, no overlaps and finite coefficients. It refuses any other LDR. Compare output to tracked file with cmp.
- Fixed wording from Stage7K: FL ring is 2048 samples, 16384 is the total number of ring-word comparisons over eight cases, not the ring length.
- No changes to the potential-defects decisions. Delay feedback primary remains corrected HPF→LPF, old overwrite only in diagnostic function. All other reported peculiarities retained.

## Historical host regression build (not runnable in dev)

The following commands were run against the research tree, not the current dev tree:

```sh
make -C sharc-cces/tests/legacy test
make -C sharc-cces/tests/legacy sanitize
```

The Makefile builds an isolated static library and links every `tests/test_legacy_*.c` program (23 with the asset test). The sanitizer build is separate, AddressSanitizer + UndefinedBehaviorSanitizer. Old one-file gcc commands in historical evidence documents refer to the pre-split snapshot; they are retained as evidence only; use the current effect-library Makefile for maintained code. No target build/measurements implied by a host run. The new asset test checks exact bank selection, duplicate banks and the LUT factory.

The local container cannot resolve github.com; the full checkout-based test was instead executed through the branch-scoped GitHub Actions workflow. See confirmed result below.

## Remaining qualification (not missing module source families)

1. Exact legacy math library/40-bit rounding, coefficient-generation instruction ordering and complete startup/preset ordering. Most sample kernels have restricted LDR-window checks; not full-system bit parity.
2. FIRA hardware window/cursor/chain alignment and true 8192-tap effective impulse response of the two historical 4096-tap halves. Software transaction reconstructed; conventional causal IR oracle explicitly separate.
3. Full audio ISR CFG, alternate cabinet configurations, output/tap/fade sequencing, original global scheduler, channel adaptation, full preset transitions and audible comparison. These are chain/integration tasks, not reason to invent module algorithms.
4. CCES build on target, hardware validation, then owner-approved bug corrections and optimization. No per-module new cycle measurements or detailed A2 slot recalculation. The research C files are explicitly excluded from all three CCES source entries; LDF, audio transport, NAM and STM32 are unchanged.

## Stage8A host qualification — PASS

Actual GitHub Actions checkout of commit `93b476111b045df84769f7c6bdc4a4dd19a85df0`: [run 51938973193](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/actions/runs/51938973193), job 160584924020, completed SUCCESS. All 21 library translation units compiled with C99, -Wall -Wextra -Werror, -ffp-contract=off, -fno-fast-math. All 23 independent test programs ran successfully in Release-like -O2 and again in the separate -O1 ASan+UBSan build. No sanitizer errors in completed run. The first run [51938807168](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/actions/runs/51938807168) compiled the full library but failed because a historical test relied on transitive string.h inclusion; commit 93b4761 adds explicit includes to the two affected tests and tracks test header dependencies. No DSP bodies changed by this fix. The checkout-based CI result supersedes earlier local-copy/uncompiled-test limitations for the modular host library.

| Selected test | Checks per build |
|---|---:|
| ROM banks and LFO assets | 219187 |
| Biquad/dynamics | 25640 |
| Chorus | 58454 |
| Delay core | 34536 |
| EQ port | 453 |
| FIR exchange and causal IR8192 | 8301 |
| Preamp / bank selection | 27580 |
| Reverb common | 11797275 |
| Reverb Default | 2290616 |
| Reverb pre/post | 983336 |
| Combined half-rate runtime | 461249 |
| Tremolo | 99498 |

Counts include memory/ring-cell comparisons, not independent full audio-chain tests. Original-window evidence remains limited to the prior pinned LDR comparisons. This is host reference qualification only: no CCES/board results, accelerator alignment or target-cycle proof. Workflow triggers only on legacy source/test changes in legacy-firmware-analysis, has read-only repository permissions and no secrets. The final documentation-only commit does not change compiled sources.
