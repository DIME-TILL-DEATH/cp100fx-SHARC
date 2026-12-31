# Ревербераторы CP100FX — независимая библиотека

Итог работ 31.12.2026. Единственный актуальный документ по переработке ревербераторов; старые рабочие планы, промежуточные логи, JSON замеров и отклонённый SIMD-эксперимент не переносятся в dev. Реализации находятся в [effect-library](../sharc-cces/tests/spatial/README.md), RV в A2-Full остаётся зарезервированным без реализации. Интеграция в DSP Framework, SPI и пресеты — отдельная задача. Исходники принятых алгоритмов: `00919d2c8a75224e9d65db473b24cbea4d3c49fe`, финальные показания владельца зафиксированы до squash в `8ac2e8a47bc212a3f9b1dcce933c3fe16fe67264`. Эти хеши — происхождение результатов, не зависимости сборки.

## 1. Состав и контракты

| Независимый модуль (префикс fx_reverb_) | Режимы |
|---|---|
| classic | Default (legacy Type 0), 2×(8 comb + 4 AP) |
| spatial | Hall, Room, Plate (1–3), своя delay network |
| nonlinear | Gated, Reverse (5–6), своя сеть, без ширины модуляции |
| legacy_spring | Spring legacy (4), fixed-offset accumulator |
| spring_parametric | Новый алгоритмический mono tank, без IR |
| spring_hybrid | Новый mono tank, выбранный ранний IR + алгоритмический хвост |

Номинальные Fs=48000, legacy core и ранний Spring 24000, нижние Spring-ветви 12000. Caller-owned state, независимое связывание, сериализованные init/reset/set/process; общие чистые примитивы и неизменяемые таблицы допустимы. Нет аллокаций, больших reset или проектирования коэффициентов в process. Legacy сохраняет локальные позиции 0..9, оригинальный wet feed (L+R)/2 и характер звучания; новые Spring используют L-only, независимый сухой L/R без задержки. Локальные индексы не являются DSP3 или preset ABI.

## 2. Legacy: память, управление, оптимизация

Монолит заменён четырьмя семействами. Default: packed ring 225280 words, legal max 223948; Spatial/NonLinear: 196608 words; LegacySpring: 32768 words (128 KiB вместо 768 KiB, max literal offset 25565). Предзадержка до 16384 words на voice; фиксированные две voices для оставшихся структурных переключений. Это не фактические требования SRAM после будущей оптимизации: массивы резервируются целиком, плюс metadata, фильтры, FIR и выравнивание.

| Mode | Size 0 core words | Size 55 | Size 127 |
|---|---:|---:|---:|
| Classic | 3099 | 29964 | 223948 |
| Hall | 9836 | 44814 | 196343 |
| Room | 9167 | 41751 | 182909 |
| Plate | 9242 | 42103 | 184463 |
| Gated/Reverse | 9767 | 44489 | 194909 |
| LegacySpring | 32768 | 32768 | 32768 |

Геометрические оценки для Spatial/NonLinear — консервативные границы по taps, не доказательство smaller-ring эквивалентности. 512 KiB — исследовательский envelope, не свободная память Full. При 512 KiB, одной voice, полном predelay и 4 KiB metadata allowance планировщик давал cap Classic/Hall/Room/Plate/LegacySpring/Gated/Reverse =100/94/94/98/127/95/95; при двух voices 69/57/57/59/127/57/57. Binding и remap не реализованы. Требуется явное согласование диапазона/качества и реальных SRAM банков; не ограничивать Size молча.

Смена Size у Classic/Spatial/NonLinear: set(3,value) коалесцирует последнее значение, 128-sample wet-only fade, dry gain фиксируется; READY отдаёт только dry и не запускает сеть. В сериализованном foreground вызвать соответствующий service_size(): 0 ещё не ready, 1 применено, -1 ошибка (wet остаётся muted). Сброс той же voice, прежний хвост теряется с разрешения владельца; новая voice для Size не запускается. Во время resize изменённые Type/Predelay отклоняются, скалярные controls принимаются, enable deferred. После service обычный fade-in; при disable dry плавно идёт к unity. LegacySpring Size меняет входной gain плавно, без reset; service_size no-op. Остальные structural transitions могут использовать retiring voice; третий запрос отклоняется. Legacy tails: 9 s quiet below -90 dBFS, без hard cap.

Приняты hot-path изменения: readonly K table 269 binary32 values (-128..140), без runtime division; literal rounding совместим с MSVC strict; inline network primitives и conditional wrap, порядок чтения/записи сохранён. CPU return FIR64 проходит два contiguous spans в исходном порядке; folded вариант (33 products/channel вместо 64) только сравнительный тест, не выбран. Stereo return 4096 products/32 frames. Host focused regression 21/21 bit-exact (7 modes × Size 0/55/127), geometry 128 Size, все 7 resize cases, GCC strict и ASan/UBSan; FIR exact fallback 131072 comparisons, folded max abs 7.15e-7 / rel RMS 1.47e-7. Нет измерений CCES/силы звучания этих legacy семейств после split; host throughput не использовать как SHARC timing.

## 3. Новые Spring

Оба алгоритма оставлены по итогам прослушивания владельцем: Hybrid предпочтительнее для длинных хвостов, Parametric интересен на других настройках; Fisher K10 предпочтительнее из двух проверенных IR. Не физически идентифицированная модель танка, а dispersive feedback prototype (Parker 2011, doi:10.1155/2011/646134; см. также [Abel et al., AES 2006](https://aes.org/publications/elibrary/elibrary-page/?id=13788)). Без автоматической gain calibration, нелинейного driver/recovery или limiter.

| Path | Fs | Delay | AP sections | Stretch K | a | Loss |
|---|---:|---:|---:|---:|---:|---|
| A | 12k | 540 | 48 | 2 | +.60 | Butterworth 4th, 3k |
| B | 12k | 756 | 48 | 3 | +.55 | Butterworth 4th, 2k |
| Upper (Parametric only) | 24k | 624 | 24 | 1 | -.72 | Butterworth 2nd, 9k |

AP recurrence v=x-a*d; x=a*v+d; state=v. A/B outputs weighted .5/.35, upper .08. DC feedback min(.97,10^(-3*Tdc/T60)); includes AP DC delay, excludes loss-filter group delay. SRC 48↔24k elliptic 8th .1dB/75dB, 24↔12k elliptic 6th .2dB/70dB; zero insertion ×2. Hybrid substitutes causal 24k FIR (1..2048 taps, one active immutable bank) for Upper, no FIR in feedback. Same two lower paths; each independent instance owns state, no shared mutable scratch.

| Local ID | Parameter | Values/default |
|---:|---|---|
| 0 | Mix | 0..127 linear, 32 |
| 1 | Type | Hybrid: Amp=0, Tank=1 default, Pedal=2, provisional Echo=3; Parametric rejects |
| 2 | Decay | T60=.15+3.85*(v/127)^2 seconds, 75 |
| 3 | Dwell | v/64, 64 |
| 4 | Tone | 1500+9500*v/127 Hz, 100 |
| 5 | Drip | 0..127, 127 |
| 6 | Tail level | 0..127, 127 |

Five scalar controls smooth at 48k; feedback at path rate. FX_ENABLE/FX_TAILS 0/1, disabled and tails enabled at init. Hybrid bind_ir only idle: immutable finite coefficients, no copy, NULL/0 unbind. Caller owns coefficient lifetime. Default Tank cannot enable until bound. Type changes only idle/populated; no double convolution. Reset preserves binding/controls, clears history. Reenable during release resumes history; from idle resets foreground. Disable ramps send down 128 samples, quiet below -90 dBFS for .5s or hard cap 12s after send zero, then 128-sample wet fade; tails-off immediate wet fade. Dry returns independently to unity.

## 4. Принятая оптимизация Spring и результаты

Scalar: phase-major AP storage, fixed SOS and paired low AP loop; block-level settled control decisions, exact tail/fade fast paths; bounded final fade; SRC specializes known positive-zero insertion first SOS while preserving all states and explicit zero arithmetic; bounded initial send fade with exact quiet/released update on zero crossing. No forced whole wet_tick inlining, no extra state. Original CPU FIR reference unchanged.

Standalone Release owner tests, ADSP-21489 rev 0.2; earlier supplied listings CCES 2.12.1/compiler 8.16.1.0, -O -Ov100 -double-size-32 -swc -g. Reference DEV_BOARD: 400 MHz CCLK / 200 MHz PCLK, actual Fs=48828.125, 32 frames =262144 CCLK, 131072 PCLK, 655.36 us. Standalone benchmark uses EMUCLK without setting board clocks, audio DMA or ISR. All below are observed stereo cycles in specified fixture, not WCET.

| Configuration | Original dense max | Original release max | Final dense min/mean/max | Final release min/mean/max | Final peak / ref | Peak speedup |
|---|---:|---:|---:|---:|---:|---:|
| Parametric | 30444 | 32279 | 11329/11330/11330 | 11367/12188/12264 | 4.678% | 2.63x |
| Hybrid synthetic FIR1 | 24428 | 26327 | 9961/9962/9962 | 9996/10820/10896 | 4.156% | 2.42x |
| Hybrid synthetic FIR1536 | 73788 | 75687 | 59312/59322/59322 | 59356/60180/60256 | 22.986% | 1.26x |

Final rows 1/6/8: dense 4096 blocks, release 6266 each, sum-derived means verified. Peak .031249; checksums 1.70584/1.69534/1.69567 match original at debugger precision; no clips, nonfinite or over-reference-budget in reported phases. Peak reduction vs original 62.01%/58.61%/20.39%. Final compared with pass5: Parametric +24 dense, +27 release mean, -1459 peak; Hybrid FIR1 -32/-29/-1515. Combined accepted for worst observed peak; individual SRC and send-fade contributions not isolated. Final peak index6261 (zero-based); expanded Parametric and FIR1536 snapshots confirm release->forced wet fade: quiet 23969→24000, released 200225→200257, forced 0→1, wet 1→127/128, send=0/dry=1. Quiet threshold sample31, first fade decrement sample32. FIR1 snapshots collapsed; all peaks 934 cycles above dense. No full target bit-exact proof from displayed checksums.

SIMD experiment closed: 384/384 target AP self-tests, exact tested buffers and MODE1 0x01011800 preserved; scalar 298 vs SIMD 244 cycles (-18.12%), yet integrated Parametric dense 11888 vs scalar 11306 and peak 14302 vs 13723 (+5.15%/+4.22%). Call/dispatch/register overhead outweighed benefit (not individually measured). Same lesson as NAM microkernels; no further microkernel or full ASM rewrite. Scalar is the sole runtime path in dev.

Earlier MAP (pass5): Parametric state 2829 words/11316 B, Hybrid 3962/15848 B, code SW 8070/8230 B; internal Block0 code, Block1 state/IR, state at 0xB2012. Same state layout in final code; final MAP not supplied. Paired AP compiler scalar DO loop II=6 per pair, upper II=3 per section. Fixed memory and timing reference do not imply Full admission. Final measured FIR1536 extra cost vs FIR1 exactly 49360 CCLK per block at both maxima, 32*(1536-1), consistent with 2 cycles/product. FIR1 is a core proxy, not no-FIR or measured FIRA. FIR1536 is synthetic, not Fisher/Roland retest.

Host focused validation before squash: GCC/Clang strict oracle and full-state differential vs pass5 for five cases (Parametric + FIR1/1024/1536/2048, 170969 scenario frames each), 8192 SRC comparisons, both fade grids all 128 values, quiet/deadline and split-block transitions, ASan/UBSan PASS. Earlier two independent Spring oracle tests covered 384000 frames per mode. Preserve frozen references in tests/reference; regression and measured fixtures are test-only. Full library CI for the merged tree must be checked separately. Final main header/status, actual clock/flags, final MAP, mono/other FIR lengths and measured-bank rows not supplied. Moving-control peaks, mixed NAM/ISR and production memory are integration qualification tasks. Standalone optimization complete, no new optimization stages requested.

## 5. IR fixtures and listening

[Listening Lab](../sharc-cces/tests/spatial/tools/spring-listen/README.md) renders actual C modules and legacy spring plus full-IR offline comparison. Owner heard both new algorithms; no final calibrated product preset. Two CC0 [raw assets](../sharc-cces/tests/spatial/experiments/spring/ir/raw/README.md) and [prepared fixtures](../sharc-cces/tests/spatial/experiments/spring/ir/prepared/README.md) preserved for reproducibility. Fisher K10 (Tank, derickgtwk/Freesound 528139), Roland RE-301 (provisional Echo, 0e0/Freesound 131034); Amp/Pedal unbound. Select L, Kaiser beta=5 polyphase conversion to 48k with original Fs/48000 amplitude factor then 24k ×2, trim0/gain0, 1536 taps, final 240 taps cosine taper. One immutable bank 6 KiB; two 12 KiB, separate from 15848 B mutable state. Three/four 1536 banks 18/24 KiB; with state about 33.48/39.48 KiB before alignment/DMA/code.

| Length | Fisher retained energy | Roland retained energy |
|---:|---:|---:|
| 1024 | 30.08% | 0.45% |
| 1536 | 48.21% | 21.05% |
| 2048 | 51.39% | 26.34% |

Fisher peak ~0.1875 ms; Roland ~54.06 ms, 1024 untrimmed misses attack. FIR response max +27.42/+31.65 dB, not calibrated; test input +/-1/32, Mix32 Dwell64 Tone100 Drip16 Tail127 Decay127. No full-scale safety claim. Prior numeric check all taps vs independent convolution max abs 4.77e-7/2.38e-7; independent SciPy prefix 16 exact, full verifier not executed in prior focused run. Raw/header SHA and preparation in per-fixture JSON are required provenance, not timing reports. Restricted TONE3000/commercial IRs and derived headers must not be redistributed without rights. Amp/Pedal candidates require cleared wet-only recordings; no silent normalization/trim.

## 6. Future integration (not implemented)

Shared FIRA resource manager owned by Framework: one accelerator, sequential TCB jobs, DMA-visible buffers and immutable coefficients, no allocation/waits in audio ISR, admission by aggregate deadline and SRAM, completion tied to block/generation, release only after quiescence. No effect-local manager, no FIRA inside feedback. Fixed extra 32-frame wet delay acceptable, dry current, align wet branches; no stale wet mixing or unbudgeted CPU fallback spike. Preserve actual IR driver/ABI and qualify against [IR/FIRA](ir-fira.md), [Framework](dsp-module-framework.md), [NAM memory](nam/production-memory.md).

HRM no-conflict estimate for N<=1024, W output samples: 49+4N+W*(ceil(N/4)+2) PCLK per channel; sum chunks for longer filters is an approximation, not measured multi-iteration time. At W32 FIR64 stereo return 1762 PCLK (1.34%), one IR4096 49604 (37.85%), two 99208 (75.69%). Spring W16 FIR1536 12450 PCLK (9.50%); combined with one cabinet4096 47.34%, two 85.19% before contention. Not hard admission; check driver/errata, DMA history N+W-1, TCB/window requirements. Original CPU FIR stays reference. [ADI HRM](https://www.analog.com/media/en/dsp-documentation/processor-manuals/adsp-214xx_hwr_rev1.1.pdf).

Historical A2-Full near-return observed peak 230444 of 262144; only 5485 to 90% guard in that measurement. No assumption Spring fits with Full. A2-Lite mathematical histories+weights minimum 20981 words (~81.96 KiB) vs Full 63106 (~246.51 KiB), not qualified MAP/cycle saving. Actual pool/placement and full chain measured in later integration. No production reverb code linked or selected by this merge.

## Reproducible tests

`make -C sharc-cces/tests/spatial test`, `make -C sharc-cces/tests/spatial sanitize`, `make -C sharc-cces/tests/spatial test-reverb`, `make -C sharc-cces/tests/spatial test-spring`, `make -C sharc-cces/tests/spatial test-spring-ir`. [Standalone bench](../sharc-cces/tests/spatial/experiments/spring/target-bench/README.md) is reusable; [Listening Lab](../sharc-cces/tests/spatial/tools/spring-listen/README.md) remains independent. Test-only frozen legacy and combined Spring references retained; unimplemented workspace planner and discarded microkernel removed from active tree.

## Native Spring migration staging

The accepted scalar sources now live under `sharc-cces/source/modules/spring/` and are removed from the independent archive. Existing host regression and listening tools consume that single source. The current CCES configurations deliberately exclude the directory pending native ops, external delay binding and FIRA contract approval. No new runtime graph or accelerator driver changes yet. See [FIRA resource manager proposal](design/fira-resource-manager.md).

## Consolidation with native FX

All six reverb families and Delay are relocated from the current dev source to `sharc-cces/source/modules/{spatial,spring}`. Regression assets, prepared IR provenance, Listening Lab and standalone harnesses are in `sharc-cces/tests/spatial/`. The old effect-library is removed; host tests compile these staged sources. They are excluded from CCES configurations until native ops, SDRAM binding and shared accelerator admission are qualified. No new graph routing, no CPU fallback or timing claims. See [FIRA design](design/fira-resource-manager.md).


External memory pass: Delay and four legacy reverb families now bind caller-owned primary and optional spare SDRAM ring extents through their init contract. No large inline ring in context; reset/structural setters clear only selected bound voice in serialized foreground. Without spare, a structural change needing overlap is rejected before mutation; the higher-level wait/retire transaction remains to be wired. Short FIR/IIR state stays in context. Common DSP and time-return primitives are shared with compact FX/ER; original scalar accumulation order preserved. Existing tests now supply independent backing for each instance. Fixed compact Makefile automatic-variable escaping and IR cancellation of an outstanding waiting claim. No new graph routing.


## Expanded spatial TestBench (candidate)

Existing 65 target cases retain keys, inputs and phase lengths; add 26 isolated cases: Delay normal/time-head crossfade (one extent), reverse/time structural switch (two); legacy reverb modes 0..6 one voice each and variant 8+mode predelay change with two voices; Parametric Spring mono/stereo; Hybrid CPU reference mono/stereo at synthetic 1/1024/1536/2048 taps. Total 91 target (89 host), 546 phases, report v1 unchanged, Count 9845 words, Stride 1. Spring stereo Parametric and 1536 Hybrid use 20000 zero-input release blocks to exercise natural tail/12 s cap; other new rows force Tails Off at release. Legacy dual rows measure change and release peaks separately, not continuous dual dense. Legacy Spring diagnostic only, no optimization. Spring short paths and CPU FIR reference history remain SRAM for comparable standalone baseline; long legacy rings are separate SDRAM leases, optional spare only for dual cases. Hybrid reference coefficients allocated from a second SRAM pool extent, not static maximum per module. No FIRA acceleration for Hybrid or FIR64 yet; these are CPU baselines, not production admission. TestBench configuration compiles spatial/spring sources; Debug/Release/SDRAM still exclude them. Bench-only serialized descriptors in source/bench/spatial_bench.c, no ISR-safe setters or graph admission implied. 

Decoder reports mean_budget_pct and max_budget_pct for every phase and supports explicit --common-cases for the 65-case old baseline versus expanded report, preserving clock, identity, phase count, fixture and unflagged shared-case checks. New flagged rows (e.g. over budget) are diagnostic, not silently considered accepted; complete reports with status 3 may be inspected. For future fully qualified reports use default strict comparison. Compare original compact hashes, report CPU mean/peak as % DSP, FIRA occupancy separately. No new board timing yet. Exact host reference tests after external-ring conversion passed normal and ASan/UBSan in run 52940472659; compact test failed at eval mkdir automatic variable, fixed here. New full CI pending.


## Expanded target baseline — 2026-12-31 (Pass 3 compact build)

Owner dump dsp-opt-stage4.dat / cp100fx_sharc_bench.map(3).xml, candidate 7d2d897, 400 MHz, 32 frames, 262144 CCLK per block. 91/91 rows; 87 unflagged, four dual-voice CPU budget failures. This is serialized TestBench with long rings in qualified SDRAM, CPU FIR reference, not production graph admission. All percentages of full DSP block budget; dense mean/peak of single voice, max for corresponding dual transition (change/release). No clipping, nonfinite, MODE1 or late-pace events. Corrected standalone FIRA dump subsequently passed all six cases; see [isolated FIRA measurements](design/fira-resource-manager.md).

| Algorithm | Dense mean DSP % | Dense peak cycles (DSP %) | Dual peak cycles (DSP %) |
|---|---:|---:|---:|
| Delay normal | 17.579 | 52076 (19.865%) | — |
| Delay reverse | 18.686 | 55248 (21.075%) | 110407 (42.117%) |
| Classic | 25.455 | 67074 (25.587%) | 133821 (51.049%) |
| Hall | 50.937 | 134448 (51.288%) | 268117 (102.279%) |
| Room | 55.347 | 145860 (55.641%) | 291609 (111.240%) |
| Plate | 43.460 | 114754 (43.775%) | 87.423% (cycles not transcribed) |
| Gated | 49.964 | 132376 (50.497%) | 266495 (101.660%) |
| Reverse | 49.784 | 131846 (50.295%) | 266871 (101.803%) |
| Legacy Spring (diagnostic only) | 44.109 | 117206 (44.711%) | 234860 (89.592%) |
| ER size 127 | 24.027 | 67261 (25.658%) | 128668 (49.083%, size 48→96 case) |

Hall, Room, Gated, Reverse dual variants 9,10,13,14 flagged 0x40; respectively 36,36,22,16 over-budget blocks (110 total). Confirms need for overlap-or-wait admission; even a single legacy spatial instance is currently far above the ~5% desired reverb load. Do not infer FIR64 accounts for the entire excess: profile SDRAM ring access, feedback network, return FIR and per-sample control separately. Legacy Spring remains Classic-only/no optimization. Foreground structural setters clearing SDRAM peak 2096464 cycles Classic, 1847058 Room, 568922 Delay reverse; not ISR cost, but must prepare spare outside audio and avoid blocking control/ISR publication. 

| Spring variant | Dense mean DSP % M/S | Dense peak cycles M/S (DSP %) | All-phase peak cycles M/S (DSP %) |
|---|---:|---:|---:|
| Parametric | 4.278/4.349 | 11214/11400 (4.278/4.349%) | 15993/17414 (6.101/6.643%) |
| Hybrid CPU FIR1 | 3.756/3.827 | 9846/10032 (3.756/3.827%) | 14625/14815 (5.579/5.651%) |
| Hybrid CPU FIR1024 | 16.335/16.406 | 42822/43008 (16.335/16.406%) | 47601/47791 (18.158/18.231%) |
| Hybrid CPU FIR1536 | 22.585/22.656 | 59206/59392 (22.585/22.656%) | 63985/65407 (24.408/24.951%) |
| Hybrid CPU FIR2048 | 28.835/28.906 | 75590/75776 (28.835/28.906%) | 80369/80559 (30.658/30.731%) |

FIR1536 minus FIR1 dense peak 49360 CCLK per block (18.829 percentage points), exact slope matching previous standalone benchmark. 1536 stereo natural release 2542 calls within 20000-block window; peak 24.951%, whole-window mean 2.946% (includes idle time). Parametric stereo natural release 2542 calls, peak 6.643%, whole-window mean 0.620%. Spring steady Parametric fits ~5% target, transition peaks above; preserve accepted math. Hybrid FIRA target roughly FIR1 CPU proxy plus scheduling/reconstruction overhead, not measured. Current CPU all-phase measurements differ from older standalone fixture/phase setup; do not claim regression without matched test.


Owner clarification (2026-12-31): always include the new Parametric Spring and Hybrid Spring in reverb comparison reports, with measured mean and peak CPU % (mono/stereo separately), and explicitly label the accepted Spring math as reference/no further algorithm optimization. Hybrid FIR offload through FIRA remains a resource/pipeline integration task, not a rewrite of the accepted Spring algorithm; distinguish measured CPU FIR reference from estimated or measured accelerated results. If program code space becomes insufficient, first exclude reverb cases and their implementation from the active target benchmark, not merely skip runtime execution; retain host regressions and source. Keep all other effects including Delay, compact FX and fixed NAM/IR/Gate; retain the standalone ER module unless a further space constraint requires review. Use historical measured Spring and other Reverb results with source/build/fixture attribution while excluded. Do not displace NAM SRAM or drop compact optimization coverage to keep reverb cases. Existing 91-case build fits, but SW16 free is only 1956 short words; prepare a compact/Delay-only benchmark profile as needed for the next source-changing pass. Keep original case keys stable and report actual word count. Return to reverb after the compact optimization phase if excluded.


## Legacy optimization consolidation

Squash-port of feature/reverb-legacy-opt at 5adcd542f4b7c89f91f4bb9ae56c673c004b4563 into feature/native-dsp-effects. Classic, Spatial and Nonlinear use the steady single-voice fixed-point path, shared exact-order paired FIR64 (existing ER helper), ordered paired tap reductions and guarded fixed nonlinear modulation address path. The current external SDRAM primary/spare ownership, resize and retirement logic remain unchanged; only tick/process suffix and network helper changes are imported. Legacy Spring and both new Spring kernels are untouched. Full-state block-vs-single-sample regression now compares the external payloads separately and normalizes pointer addresses in a local copy; paired FIR regression carried over. Direct-driver standalone FIRA64 experiment retained under tests/spatial/experiments/reverb/target-bench, not linked to firmware. Active TestBench still excludes Reverb, so previous target measurements remain historical; no measured new CPU gain. No effect-library directory in consolidated tree. This is an adapted squash port, not a merge into dev.
