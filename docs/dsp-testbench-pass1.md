# DSP TestBench — Pass 1 hardware result (2026-12-31)

Owner supplied `effects-opt-stage2.dat` (SHA-256 `c7f69dff15ac8e928250a16e4f3f1274d17a7d61f0aed55a40acf8b332f499c4`) and `cp100fx_sharc_bench.map(1).xml` (SHA-256 `e50f23183ea15610ca2b03490de8adb340c267f7017263ac554abf99352ef0bb`). Expected source commit a4f3c59; exact build SHA not embedded. Compared directly with original Baseline 0 dump and MAP.

65/65 cases, 390 phases, 119456 blocks. Identical report headers, phase hashes, peak bits, block/callback/changed counts, fixture CRC, state words, jobs/misses. No flags, nonfinite, clips, MODE1 changes, deadline or pace misses. This establishes parity for these measured fixtures, not all inputs. Full ISR not measured.

| Module | mono all-phase peak B0 → P1 | stereo all-phase peak B0 → P1 | mono dense peak B0 → P1 | stereo dense peak B0 → P1 |
|---|---:|---:|---:|---:|
| EQ | 11079 → 4201 | 20472 → 6827 | 10838 → 3259 | 20231 → 5886 |
| Master EQ | 6968 → 3189 | 12233 → 4730 | 6742 → 2259 | 12039 → 3828 |
| Chorus | 17209 → 17213 | 18319 → 18294 | 16983 → 16253 | 18214 → 17618 |
| Flanger | 9844 → 9848 | 18053 → 18060 | 9618 → 9048 | 17859 → 17229 |
| Phaser | 9236 → 9240 | 16741 → 16748 | 9010 → 8348 | 16547 → 15885 |
| Tremolo | 10870 → 10874 | 19562 → 19573 | 10644 → 9980 | 19521 → 18857 |
| Resonance Filter | 10506 → 10510 | 19403 → 19422 | 10366 → 9733 | 19318 → 18693 |
| Compressor | 8955 → 8959 | 9361 → 9355 | 8729 → 8065 | 9284 → 8621 |
| Gate | 2362 → 2362 | — | 2106 → 2106 | — |
| NAM | 228428 → 228428 | — | 228266 → 228266 | — |
| IR (mono-to-stereo) | — | 2937 → 2937 | — | 2937 → 2937 |
| Early Reflections | — | 162537 → 149887 | — | 85581 → 79095 |

ER size0/48/127 dense peaks 74457→68223 / 80673→74835 / 85581→79095. Dense means 72719.29→60705.28 / 78699.06→66953.02 / 83519.32→71733.32. Dual-voice size48→96 peak 162537→149887; mean 161019.41→137433.75; natural release peak 87033→80687, calls unchanged 5596. Geometry setter 142715→142758 ticks, separate from audio processing. No change in external ring ownership. ER remains too costly for A2-Full.

MAP: only SW16 used changes 49839→51624 words (+1785 16-bit words, 3570 bytes); free 40536. Data region usage and all report state sizes unchanged. No stack high-water proof. NAM+Gate+IR+two EQ isolated peak sum 265278→244755 (101.20→93.37% of deadline); 17389 ticks to hard deadline, already above 90% design target without assignable FX or ISR overhead. This is not a joint measured peak.

## Pass 2 candidate
- Flanger and Phaser: native inline first-order, phase, triangle, ramp and main per-sample kernel, passing control pointers instead of expanded argument lists. Original kernels remain for reference. Exact original operation grouping, no phase sharing or LUT change.
- Resonance Filter: inline modulate/core/dispatch with direct original deterministic RNG provider on trigger (no indirect call in native hot path). Preserve mode/filter/LFO validation, signed envelope, random reseed, rounding and dry polarity.
- ER: paired FIR64 loop with one coefficient traversal, two independent oldest-to-newest accumulators and two contiguous spans. Independent scalar fallback for unequal cursors. Host test compares original per-tap-wrap outputs and ring/cursor state across all 64 starting cursors, equal/unequal offsets and 130 successive samples each.
- No explicit SIMD/ASM, approximate math, context layout changes, ring relocation, DSP3/graph changes, or NAM/Gate/IR/CLASSIC changes. Remaining compact effects unchanged from Pass 1. Host CI and hardware parity/performance pending; no gains claimed. Keep report layout and compare to both Pass 1 and Baseline 0. Next run same TestBench, 7037 words and MAP. If any hashes change, investigate before accepting; retain Pass 1 as measured reference.

**Hardware result:** [Pass 2 measured comparison and Pass 3 candidate](dsp-testbench-pass2.md): all 390 phase hashes match; FL/PH/RF and ER peaks reduced.
