# Pass 3 compact measurements and expanded TestBench — 2026-12-31

Target build reported by owner: working branch candidate 7d2d897 (exact local build SHA not independently embedded in report), CCES 2.12.1, DEV_BOARD ADSP-21489. Inputs: dsp-opt-stage4.dat, cp100fx_sharc_bench.map(3).xml. Report v1, 9845 words, 91/91 rows, 546 phases, status 3, 4 flagged rows (spatial dual-voice deadline failures only; see [Reverb measurements](reverb.md)). CCLK 400 MHz, budget 262144 CCLK, 32 frames, nominal measured configuration sample rate 48828.125 Hz, PMCTL 0x00D20010, MODE1 0x01011800, empty interval 16. Header matches prior 65-case target except row counts and status. No clips, nonfinite, MODE1 or late-pace events; IR 1443 jobs, zero misses. Isolated timings, not combined audio ISR/WCET.

## Compact results

Mean is the largest dense mean among variants of a given module/channel count, peak is the largest dense peak. Max all phases includes transition/release; foreground setter timings excluded. All percentages relative to 262144 CCLK. M/S = mono/stereo. Prior peak from Pass 2 (effects-opt-stage3.dat).

| Module | Channels | Dense mean DSP % | Dense peak cycles (DSP %) | All-phase peak cycles (DSP %) | Prior dense peak cycles |
|---|---|---:|---:|---:|---:|
| EQ | M | 1.244 | 3260 (1.244%) | 4202 (1.603%) | 3259 |
| EQ | S | 2.246 | 5887 (2.246%) | 6828 (2.605%) | 5886 |
| Master EQ | M | 0.862 | 2260 (0.862%) | 3190 (1.217%) | 2259 |
| Master EQ | S | 1.461 | 3829 (1.461%) | 4731 (1.805%) | 3828 |
| Chorus | M | 4.858 | 12735 (4.858%) | 13694 (5.224%) | 16253 |
| Chorus | S | 5.366 | 14068 (5.367%) | 14743 (5.624%) | 17618 |
| Flanger | M | 2.170 | 5689 (2.170%) | 6489 (2.475%) | 5688 |
| Flanger | S | 4.009 | 10510 (4.009%) | 11341 (4.326%) | 10509 |
| Phaser | M | 1.955 | 5126 (1.955%) | 6337 (2.417%) | 5125 |
| Phaser | S | 3.774 | 9894 (3.774%) | 10921 (4.166%) | 9893 |
| Tremolo | M | 3.555 | 9341 (3.563%) | 10235 (3.904%) | 9980 |
| Tremolo | S | 6.676 | 17546 (6.693%) | 18294 (6.979%) | 18857 |
| RF | M | 2.656 | 7172 (2.736%) | 7949 (3.032%) | 7171 |
| RF | S | 5.017 | 13570 (5.177%) | 14299 (5.455%) | 13569 |
| Compressor | M | 2.359 | 6185 (2.359%) | 7139 (2.723%) | 8065 |
| Compressor | S | 2.607 | 6835 (2.607%) | 7704 (2.939%) | 8621 |
| Gate | M | 0.804 | 2107 (0.804%) | 2363 (0.901%) | 2106 |
| NAM | M | 87.073 | 228265 (87.076%) | 228422 (87.136%) | 228266 |
| IR | M→S | 1.325 | 3473 (1.325%) | 3473 (1.325%) | 2937 |

Chorus dense peaks M/S by variant: 0 5983/7316; 1 5983/7924; 2/3 12735/14068; 4 6911/9780; 5 6399/7732. The triple-tap variants 2/3 changed all five active phase hashes for both channel configurations (20 phases total). Across the original 65 rows 370/390 phase hashes identical; 4 peak_bits changed, 6 phase records changed state_words (IR context); blocks/calls/changed/fixture CRC/jobs/misses identical. Treat Chorus 2/3 as unaccepted pending target precision diagnosis, not merely a hash-only optimization success. Compare separately compiled legacy three-tap path vs inline intermediate precision; no approximation accepted by host parity alone. Other Chorus variants retain hashes. Tremolo/Compressor retain hashes. Tremolo mono triangle variant 1 peak 3709 (1.415%); stereo linked triangle 6346 (2.421%), true-stereo triangle 6461 (2.465%); true-stereo saw variant 5 remains 17546 (6.693%). Prioritize EQ, Tremolo, Chorus; avoid new code-size growth until MAP is addressed.

IR manager CPU overhead vs prior dense peak +536 CCLK (+0.2045 percentage points of DSP). This is only CPU call cost; no measured accelerator occupancy. 1443 jobs, zero misses. The submitted fira-opt-stage1.dat has 118 words identical to CPU dump prefix and magic 0x44534231, not FIRA magic 0x46495231. Corrected export `fira-opt-stage1(1).dat` subsequently received and validated, 118 words, status 2. See [FIRA hardware probe results](design/fira-resource-manager.md); isolated completion only, combined ISR scheduling still pending.

## MAP constraint

| Region | Pass 2 used/free | Expanded used/free | Width |
|---|---:|---:|---:|
| mem_block0_sw16 | 52059 / 40101 | 90204 / 1956 | 16 bit |
| mem_block1_dm32 | 8192 / 0 | 8192 / 0 | 32 bit |
| mem_block1_heap32 | 8192 / 0 | 8192 / 0 | 32 bit |
| mem_block2_pm32_rest | 15470 / 15762 | 15470 / 15762 | 32 bit |
| mem_sdram_cold | 12789 / 11 | 12789 / 11 | 32 bit |
| mem_sdram_free | 0 / 8375808 | 0 / 8375808 | 32 bit |

SW16 97.878% occupied, only 1956 short words (3912 octets) remaining. MAP includes expanded test harness plus spatial kernels; not production MAP. Long rings allocated dynamically at runtime, not included in static region used count. NAM pools remain 32768+32768 words. Prioritize shared code and remove duplicated benchmark paths rather than moving long spatial data into NAM SRAM. Latest full host CI 52941722897 passed; no production graph admission or merge to dev.


Owner clarification (2026-12-31): always include the new Parametric Spring and Hybrid Spring in reverb comparison reports, with measured mean and peak CPU % (mono/stereo separately), and explicitly label the accepted Spring math as reference/no further algorithm optimization. Hybrid FIR offload through FIRA remains a resource/pipeline integration task, not a rewrite of the accepted Spring algorithm; distinguish measured CPU FIR reference from estimated or measured accelerated results. If program code space becomes insufficient, first exclude reverb cases and their implementation from the active target benchmark, not merely skip runtime execution; retain host regressions and source. Keep all other effects including Delay, compact FX and fixed NAM/IR/Gate; retain the standalone ER module unless a further space constraint requires review. Use historical measured Spring and other Reverb results with source/build/fixture attribution while excluded. Do not displace NAM SRAM or drop compact optimization coverage to keep reverb cases. Existing 91-case build fits, but SW16 free is only 1956 short words; prepare a compact/Delay-only benchmark profile as needed for the next source-changing pass. Keep original case keys stable and report actual word count. Return to reverb after the compact optimization phase if excluded.
