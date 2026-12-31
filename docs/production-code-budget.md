# Production program memory audit — 2026-12-31

## Evidence

CCES 2.12.1 ADSP-21489 TestBench MAPs supplied by owner, not production linker maps. Count SW16 INPUT_SECTION sizes grouped by INPUT_FILE; region totals from MEMORY words_used/words_unused. Do not mix 16-bit code words, 32-bit data words and 48-bit normal-word instruction memory. mem_block0_sw16 capacity 92160 short words = 180 KiB. Some sections have shared functions and alignment; counts are not predictions of dead-strip savings.

| MAP | Profile | Used SW16 words | Free |
|---|---|---:|---:|
| map(3) | Pass 3 full reverb and compact bench | 90204 | 1956 |
| map(6) | Pass 6 multiple EQ and modulation probes, no reverb | 72477 | 19683 |
| map(8) | Pass 7 modulation probes, no EQ comparisons or reverb | 64806 | 27354 |

Pass 7 direct benchmark object sections: dsp_bench 8841, fira_bench 1806, spatial_bench 277 = 10924 words (11.85% of region, 21.34 KiB). Other linked sections plus padding 53882. Production excludes bench code but pulls in live audio, SPI/control and graph paths not referenced in this stopped-audio image. Thus 53882 is not a measured production size. Pass 7 module objects include multiple reference and candidate implementations.

| Pass 7 module directory | SW16 words (all linked object sections in directory) |
|---|---:|
| Chorus | 8074 |
| Tremolo | 6380 |
| Phaser | 5211 |
| Flanger | 4692 |
| Resonance Filter | 4397 |
| Compressor | 3366 |
| Early Reflections | 3280 |
| Delay (fx_delay, xfade, legacy_delay) | 4334 |

Historical Pass 3 EQ/Master EQ module objects 7280 words (C implementation, not chosen mixed C/SIMD); Pass 6 EQ/Master EQ incl eq_cascade.asm 10479 words (multiple candidates, not production). Historical Pass 3 reverb object sections 26482 words: new Parametric+Hybrid Spring 9380, Classic/Spatial/Nonlinear and shared reverb helpers 13572, Legacy Spring 3530. These predate latest legacy squash port. No inference that newer code will have same size.

Illustrative arithmetic only, using Pass 7 non-bench remainder and historical C EQ/reverb sizes; excludes extra live-control code, future new effects and removal of unused variants:

| Added back | Total SW16 | Free |
|---|---:|---:|
| EQ/Master EQ + both new Springs | 70542 | 21618 |
| Also Classic/Spatial/Nonlinear | 84114 | 8046 |
| Also legacy Spring | 87644 | 4516 |

All reverb plus Pass 6 experimental EQ instead of historical C EQ: 90843 words, 1317 free. These sums combine different builds, are not upper bounds or actual link results. A full future production set is plausible but cannot be certified without a link-only/full Release MAP with the intended selected algorithms and actual registry reachability. Existing production configurations exclude spatial/spring, EQ ASM not promoted yet. Future pitch/ADT/octaver/tone stack not costed here.

## Mono vs stereo

Pass 7 SW16 sections containing a nonzero-size symbol with mono in the name total 9435 words: Chorus (native+legacy) 2591, Tremolo 1812, Phaser 1413, Compressor 1237, Resonance Filter 1219, Flanger 1163. This includes candidate code and sections may have shared references; it is not guaranteed removable size. Keep true mono on pre-NAM FX1. Pass 7 Flanger context 2094 mono vs 4159 stereo normal words, so forcing stereo doubles its state and risks the shared 8704-word non-NAM pool; never borrow NAM pools. Chorus mono and stereo both 2108 words because one wet ring is shared, but processing and routing differ. Avoid running two channels of audio to implement a mono effect. EQ mono is accepted 1.245%, do not change it for code-size speculation.

Current A2-Full assignment admits Resonance Filter only in FX1; stereo RF is unnecessary for that production menu, retain host regression. ER and reverb belong to stereo spatial stages; do not compile unused mono variants there if menu agrees. Compressor/delay/pitch slot support to be decided per profile, not removed arbitrarily. Master EQ is a generic tested module, not a required dedicated A2-Full EQ menu type; link only if a real profile uses it. Keep classic-only preamp/power amp excluded. Share cold init/reset/parameter/transaction code and reusable kernels when profitable, preserve specialized hot path and small context. Select one qualified implementation per channel shape, no benchmark probes or old references in final image. Do not remove true mono simply to fit an experimental TestBench.

## Next qualification

Produce Release MAP of intended production registry with all requested modules reachable (or a link-only size audit profile before live routing is ready); compare per-object sections and normal/short-word data regions, measure real heap and stack use. Aim for 10–15% SW16 reserve as an engineering proposal, not owner mandate. If short on code, remove dead variants first, then share cold paths and remove channel shapes unavailable in the actual menu; only then evaluate common mono/stereo engine with one-channel work/state and measured timing. No NAM SRAM displacement or unqualified code execution from external SDRAM. Keep FIRA exclusive, no IIRA. No changes to LDF or production sources in this audit.

## Tremolo rate decision

Legacy rate_step max .000301 cycles/sample = ~14.697 Hz at 48828.125 Hz. Time override is .02083333395 / ms, allowing ~1017 Hz phase increment at 1 ms (actual wrap quantization differs). Pass 7 dense fixture Rate=96, ~8.42 Hz, Shape=64; high-rate fallback is not the sole reason for the observed peaks. The guard also rejects segments near zero crossings/wrap, with repeated setup. Owner permits reducing maximum LFO rate if beneficial. Proposed next candidate cap effective step at normal Rate max, or minimum tap period 70 ms (~14.53 Hz), including both mono and stereo and documenting controller/UI range; no wire format change. Time=0 still returns to Rate. Do not claim cap alone solves dense peaks. Next benchmark bounded-cost LFO, fast whole-segment fallback without repeated setup, worst shape/rate/phase and gain/audio error. No new SRAM LUT and no rate limit code change in this audit.
