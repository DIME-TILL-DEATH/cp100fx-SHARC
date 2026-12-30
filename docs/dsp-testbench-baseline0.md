# DSP TestBench — Baseline 0 (2026-12-31)

Owner supplied `effects-opt-stage1.dat` (7037 hexadecimal words; SHA-256 `a3f0c0666e834e72607d78b4f25dc3480476973d07b212cf47e7c7da22208c2a`) and `cp100fx_sharc_bench.map.xml` (SHA-256 `2a16e090e5ae627933d00a0e0b5b6564a8af4e5768a8664ba5fcfba5b9b4f387`). The filenames and hashes identify the original files; exact built source SHA was not embedded or independently reported (expected native migration after 8a0defb, before optimization; 9465c74 is documentation-only). MAP identifies ADSP-21489 and CCES 2.12.1. Raw files retained by owner; summary here is not a replacement for the complete baseline report.

## Report validation

Magic 0x44534231, v1, status 2, 65/65 cases, 390 phases, 119456 blocks, 0 failed rows, clips, nonfinite, mode1 failures, over-budget or late-pace events. All off phases have zero callback invocations. EMUCLK empty interval 16 ticks; no subtraction. PMCTL 0x00D20010, MODE1 0x01011800, derived core 400 MHz, rounded 48828 Hz, 32 frames, deadline 262144 ticks. No independent clock measurement. IR 1443 jobs, zero misses; NAM 1572 blocks, fixture CRC 0x9A309E46 (decimal 2586877510). All timings are isolated callback/needs-process measurements, not combined audio ISR or guaranteed WCET.

| Module | mono dense max | mono all-phase max | stereo dense max | stereo all-phase max |
|---|---:|---:|---:|---:|
| EQ | 10838 | 11079 | 20231 | 20472 |
| Master EQ | 6742 | 6968 | 12039 | 12233 |
| Chorus | 16983 | 17209 | 18214 | 18319 |
| Flanger | 9618 | 9844 | 17859 | 18053 |
| Phaser | 9010 | 9236 | 16547 | 16741 |
| Tremolo | 10644 | 10870 | 19521 | 19562 |
| Resonance Filter | 10366 | 10506 | 19318 | 19403 |
| Compressor | 8729 | 8955 | 9284 | 9361 |
| Gate | 2106 | 2362 | — | — |
| NAM | 228266 | 228428 | — | — |
| IR (mono-to-stereo) | — | — | 2937 | 2937 |
| Early Reflections | — | — | 85581 | 162537 |

NAM+Gate+IR isolated all-phase peak sum 233727 (89.16% of deadline), 28417 to hard deadline, 2202.6 to 90% target. With two EQ peaks sum 265278 (101.20%). Do not equate this arithmetic to simultaneous measured peak or account for ISR overhead by subtraction of the timer alone.

ER: size0 steady dense peak 74457, size48 80673, size127 85581. Dual-voice size48→96 peak 162537 (62.00%), dense-to-change mean 78699.06→161019.41. Foreground geometry setter peak 142715 ticks (separate from callback; actual ISR preemption/contention not measured). Natural release peak 87033, 5596 calls of 8192 release blocks, ~3.67 s. 33147 state words including 32768 external words and 379 context words.

## MAP

Primary FX pool 5632 words at 0xBC000–0xBD5FF; secondary 3072 words at 0xC366E–0xC426D. IR 12396 words at 0xC0600. Block2 PM32 rest 15470 used, 15762 unused words (not automatically available to FX). Block0 SW16 49839 used, 42321 unused 16-bit words. Stack/heap and NAM reservations remain separate. NAM external staging 12789 words at 0x200000, 11 reserved words unused; external runtime pool 0x203200–0x9FFFFF, 8375808 words, no static allocations. Bench L/R 32 words each, even aligned at 0xBA004 and 0xBA024. MAP does not measure stack high-water or dynamic external workload. Long spatial buffers remain in qualified SDRAM by owner decision.

## Pass 1 candidate

Eight compact effects: dedicated settled-unity loop, bypass ramp still used for transitions, exact dry+(wet-dry)*g expression retained. EQ/Master EQ: fixed-length DF2 and first-order inline hot helpers preserving operation order; original kernels still serve frozen reference. ER: precomputed immutable float tap weights, remove repeated SDRAM reads of unchanged all-pass taps, local cursor/ring addressing, same-order two-span FIR64, frozen original wrap FIR in host reference. No DSP3, topology, NAM, Gate, IR, Preamp or Power Amp changes. No LUT approximation, SIMD/ASM, FIRA reassignment or buffer relocation. Exact hashes are the target acceptance check; compiler evaluation/float contraction or timing may differ, so performance gains and numerical parity not claimed before hardware run. Do not mix with other code changes or change report layout. Next run same TestBench configuration, export count 7037, compare all 390 phase hashes and max/mean ticks; investigate any changed hash before accepting. If code-size growth is material, verify MAP. Later passes can address paired stereo, expensive waveform math, and ER dual-voice policy independently.

**Hardware result:** [Pass 1 measured comparison and Pass 2 candidate](dsp-testbench-pass1.md). The predicted improvements were confirmed for EQ/Master EQ and ER; all tested phase hashes match.
