# HANDOFF — CP100FX SHARC

> **Актуальный handoff (25.12.2026): FULL A2-FULL PIPELINE TARGET PASS.** Owner Release simulator: build_id=0x46554c31, status=2 stage=6, 17444 checks, max_error=1.19209289e-7, MODE1 preserved, 40 blocks min/avg/max=263084/263084/263099 cycles; 8221/8221/8222 cycles/sample including wrapper. Budget 294912/block, worst observed spare 31813 cycles/block (10.79%). N2P1 fixture load, reset, 23-layer oracle parity, long-wrap, replay closed. НЕ повторять эти тесты или ring-SIMD/idle probe без конкретной причины. Release map успешного harness (map(2).xml) подтверждён: 549 NW code, 198 scratch, 696 MODEL, оба 32K hot pools, N2P1 12639 words, fixture/ABI 22611 words, Block 2 remainder free 9205 words, external RAM unused. Isolated harness memory gate closed. Следующий шаг: production SRAM layout, interrupt-safe ABI policy, N2P1 integration with STM32 compatibility and audio-path deadline validation. Изолированный тест использует synthetic weights и masked interrupts; production SRAM/deadline и physical board ещё не подтверждены. PR #5 остаётся Draft.

Краткий постоянный контекст проекта. Правила разработки и навигация: [docs/AGENTS.md](docs/AGENTS.md). Архитектура и аппаратная база: [docs/](docs/README.md).

**Репозиторий:** [cp100fx-SHARC](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC)  
**Связанный репозиторий:** [pangaea_cp100fx](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx)  
**Основная интеграционная ветка:** `dev`  
**База NAM:** `feature/nam-a2`  
**Рабочая ветка текущего A2-Full этапа:** `feature/nam-a2-full-streaming` (от `dev`)

## Назначение и архитектура

- STM32F405 управляет устройством, UI, настройками и периферией.
- ADSP-21489 выполняет цифровую обработку аудио.
- AK4621 — стерео ADC/DAC.
- SHARC принимает ADC stream через SPORT3 RX/DMA, обрабатывает блоки и передаёт через SPORT0 TX/DMA в DAC.
- SRU связывает SPORT/PCG и физические DAI pins; DMA переносит слова между SPORT и памятью.
- Базовый аудиотракт проверен владельцем: сигнал слышен на выходе наушников. Текущая standalone-обработка использует master/expression gain; это не bit-exact bypass.

## Постоянная аппаратная база DEV_BOARD PN_EB_V1A

- SHARC: ADSP-21489, CLKIN 25 MHz.
- Codec: AK4621.
- SHARC clocks: MCLK DAI_P08, BICK DAI_P06, LRCK DAI_P09.
- Audio data: ADC SDTO → DAI_P10 → SPORT3 RX; SPORT0 TX → DAI_P20 → DAC SDTI.
- Для MCLK требуется перемычка XP2 pin 43 (DAI_P08) ↔ XP2 pin 30 (MCLKI).
- DEV_BOARD pin map: [docs/board-pinout.md](docs/board-pinout.md).

## NAM implementation direction

- Все NAM исходники для SHARC находятся в `sharc-cces/source/nam/`; тесты — в `sharc-cces/tests/nam/`, постоянная документация — в `docs/nam/`.
- Host converter разбирает NAM JSON и создаёт N2 v1 binary; SHARC JSON не разбирает. Формат: 40-byte header (10 × 32-bit words), CRC32, float32 payload в Core weight order; спецификация — [docs/nam/a2-binary-format-v1.md](docs/nam/a2-binary-format-v1.md).
- Host converter поддерживает standalone WaveNet и SlimmableContainer с обязательным `--variant lite|full`; target N2 loader использует uint32_t word API, совместимый с 32-bit addressable SHARC words.
- A2 reference прошёл локальное numerical comparison с generic NeuralAmpModelerCore 0.7.0 для Lite/Full и реальных submodels; подробности в локальном отчёте владельца.
- A2-Full reference использует segmented-history API: 23 layer rings + отдельный head ring. Кольца обязаны быть разнесены по нескольким translation units (иначе li1040); проверенная раскладка — в [docs/nam/a2-full-sharc-plan.md](docs/nam/a2-full-sharc-plan.md).
- Одна активная модель и горячий inference working set в первую очередь размещаются во внутренней памяти ADSP-21489. Внешняя SDRAM может рассматриваться для cold/staging данных только после проверки контроллера, linker placement, DMA visibility и worst-case latency; multi-preset management отложен.
- Приоритет — максимально быстрая inference реализация: общий A2 reference → converter → A2-Full two-PE/SIMD → A2-Lite → A1.
- Независимый A2 reference поддерживает 3- и 8-канальные конфигурации; первым оптимизируется A2-Full (8 каналов). Код hx-stomp-nam не копируется.
- Scalar backend (prepacked traversal-order weights, segmented rings, block API до 32 frames) остаётся correctness baseline: host tests Lite/Full и CCES Debug/Release проходили; A2-Full в simulator совпадал с reference бит в бит. Release: 52,933 cycles/sample (1,693,883 на блок) при бюджете 9,216 — в 5.7 раза больше. С тремя копиями весов линковка зависит от порядка объектов; подробности в [docs/nam/a2-full-sharc-plan.md](docs/nam/a2-full-sharc-plan.md). На плате не запускался.
- Собственные SHARC kernels используют идеи SIMD, pairwise weight layout и memory scheduling из [nocaseguy/hx-stomp-nam](https://github.com/nocaseguy/hx-stomp-nam); автор и проект указываются в NAM documentation. Paired-ASM подтверждён harness v5, но пока не интегрирован в streaming/audio path; актуальная работа ведётся в `feature/nam-a2-full-streaming`.
- NAM вызывается из существующего audio block callback; SPORT/DMA/SRU architecture не меняется.
- Подробности и критерии: [docs/nam-sharc-porting.md](docs/nam-sharc-porting.md).

## Текущая NAM готовность

- Portable A2 reference (3/8 channels) numerically cross-checked against pinned Core generic WaveNet; local report: zero harness failures, block-size invariance and reset parity.
- Host C/Python tests, converter и word loader проверены на Windows (GCC 8.1/15.1); CCES 2.12.1 Debug/Release собирается.
- В ADSP-21489 simulator word loader + reference для Lite и Full дают вывод, идентичный host; раскладка A2-Full помещается во внутреннюю память вместе с текущим приложением.
- Неоптимизированный reference в simulator не укладывается в бюджет 9,216 cycles/sample (Full ≈ 60,000, Lite ≈ 20,700) — это не оценка будущего kernel.
- Первый `nam_a2_simd_conv8()` прошёл host/UBSan, CCES Debug/Release и Simulator numerical checks, но CCES 2.12.1 сгенерировал скалярный MAC path (только PEx); PEYEN присутствовал лишь в недостижимой ветке taps=0. PM/DM placement и 64-bit alignment подтверждены. Release: 597/1,182 cycles для 6/15 taps против scalar reference 582/1,158. Это одна convolution position, не полная модель.
- Вторая итерация микрокернела меняет порядок циклов на tap → input → output, загружает history scalar до внутреннего output loop и ставит SIMD_for на этот loop. Это экспериментальная попытка получить независимые соседние MAC по выходным каналам; SIMD codegen ещё не проверен. Следующая проверка — ассемблер CCES и PEYEN именно вокруг вычислительного MAC loop, затем повтор Simulator сравнения/замеров.

## Производительность

CCES Cycle Accurate Simulator используется для ранней оценки; итоговые cycles/sample и worst-case block cycles измеряются на ADSP-21489 через EMUCLK. Не использовать single-step, breakpoints или printf в измеряемом участке. Текущий DMA block = 32 frames; 64 frames — отдельный latency/performance эксперимент.

Опубликованные hx-stomp-nam cycle measurements — ориентир для постановки целей, не гарантия на ADSP-21489. Любой результат подтверждается на нашей плате: worst-case cycles/sample, block time, SRAM footprint и запас до audio deadline. Внутренняя память — единственная память активной модели на первом этапе.

## Текущая задача — продолжать существующий full-pipeline ASM port

**Направление уже выбрано и повторно не обсуждается:** реализуем непрерывный двух-PE A2-Full pipeline по архитектуре HX reference. Не возвращаться к per-tap ring-SIMD, повторному сравнению с C-layer, повторному запуску уже пройденных host/UBSan/CCES harness tests или повторному проектированию архитектуры.

### Что уже сделано и проверено

- Полный экспериментальный pipeline source уже подготовлен: `sharc-cces/experiments/nam/nam_a2_full_pipeline.asm`. Он основан на HX continuous-loop design: paired PEx/PEy MAC, непрерывный tap loop, fused residual/next-ring writes, activation accumulation и head.
- Packer и host invariants уже добавлены: `sharc-cces/source/nam/tools/nam_a2_full_pack.py` и `sharc-cces/tests/nam/test_nam_a2_full_pack.py`.
- Первоначальная попытка включить ASM в обычную CCES-сборку выявила несовместимость исходного HX assembler syntax с CCES 2.12.1. ASM изолирован от Debug/Release application builds через исключение `experiments/` в `.cproject`. Это исправило default build boundary, **но не портировало сам ASM**.
- Владелец подтвердил host clean, UBSan, application Debug/Release и streaming-harness Debug/Release на run `20261225_003942`.
- Владелец запустил streaming-layer Release DXE в ADSP-21489 Cycle Accurate Simulator: harness v2, `build_id=0x53545232`, `status=2`, 11,178 checks, все failure fields нулевые. Эти проверки завершены; не просить повторять их без конкретного изменения, которое действительно затрагивает соответствующий код.
- Ring-SIMD эксперимент численно корректен, но отвергнут по скорости: 1,482/3,508 cycles/call против 1,075/2,089 cycles/sample у полного C-layer. Он закрыт. Не возвращаться к нему и не предлагать его дальнейшую оптимизацию.

### Единственная текущая инженерная задача

Продолжить **портирование уже существующего** `nam_a2_full_pipeline.asm` на синтаксис CCES assembler. Первый проход синтаксиса и отдельный ADSP-21489 CCES project + LDF подготовлены в `sharc-cces/experiments/nam/`. Не начинать новый pipeline с нуля и не повторять исследование HX-архитектуры.

Первый проход устранил известные несовместимости исходного HX syntax: `.equ` заменён на `#define`, абсолютные `.section`/`.space` — на CCES `.SECTION`/`.VAR`, bit-operation masks передаются числовыми константами. Для DO/UNTIL сохранена документированная форма SHARC с end-label; если assembler её отклонит, нужен точный свежий diagnostic, а не предположительная смена loop control.

Создан отдельный проект `sharc-cces/experiments/nam/` с собственным `nam_a2_full_pipeline.ldf` и минимальным idle `main()`. LDF задаёт code `0x8C200..0x93FFF`, scratch `0xC0000..0xC00FF` и runtime model metadata/head-ring reservation `0xC0100..0xC02A3` (420 words). Это предварительная раскладка; подтвердить её может только фактический Release linker map.

Следующий шаг: собрать только новый `nam_a2_full_pipeline` project в CCES 2.12.1 Debug/Release, сохранить assembler listing и проверить Release map (code, PM/DM banks, scratch, model data, stack/heap, DMA, alignment/fragmentation). Не включать экспериментальный ASM обратно в обычный application project.

После успешной сборки двигаться непосредственно к full-pipeline target harness: сначала проверить адресацию/инициализацию и numerical parity полного 23-layer pipeline с независимым A2 reference, затем cycles/sample и memory fit. N2P1 loader/repacker решать как часть обеспечения данных для этого pipeline, не подменяя им работу над ASM.

### Запрет на повтор уже закрытой работы

- Не предлагать повторно запускать `run-nam-tests.ps1`, host clean, UBSan, application Debug/Release или streaming-layer Debug/Release: свежий успешный отчёт уже есть.
- Не просить повторно запускать streaming-layer DXE: v2 target simulator уже PASS.
- Не возвращаться к ring-SIMD, per-tap MAC, его бенчмарку или сравнению его скорости с C.
- Не тратить итерации на повторное подтверждение выбранной HX continuous-pipeline архитектуры.
- Повторять существующие тесты допустимо только при изменении затронутого ими кода или при обнаружении конкретной причины сомневаться в прежнем результате. В таком случае назвать причину и минимальный необходимый тест, а не запускать весь набор автоматически.

Исторические разделы ниже сохраняют ход разработки. Если их старые статусы "pending", "not run" или "next" противоречат этому актуальному handoff, считать их superseded результатами и решениями, зафиксированными выше и в последнем разделе streaming-layer simulator v2.

## Репозитории

- SHARC: https://github.com/DIME-TILL-DEATH/cp100fx-SHARC
- STM32: https://github.com/DIME-TILL-DEATH/pangaea_cp100fx
- NAM Core: https://github.com/sdatkinson/NeuralAmpModelerCore
- SHARC NAM reference: https://github.com/nocaseguy/hx-stomp-nam

- Текущий эксперимент содержит scalar control, SIMD_for, C pair-major и explicit paired-ASM. `nam_a2_simd_pair_asm_conv8()` обрабатывает все 8 выходов четырьмя вызовами pair-kernel; PEx считает канал 2p, PEy — 2p+1 одного отсчёта. Это только convolution position, не полная модель. Host regression и target harness расширены. CCES application Debug/Release builds подтверждены владельцем; runner обновлён на ADI headless builder `com.analog.crosscore.headlesstools`. Следующий шаг — прогнать runner, получить изолированный Release DXE и вручную запустить его в ADSP-21489 Cycle Accurate Simulator.


## Simulator harness output capture follow-up (24.12.2026)

The owner ran the standalone Release harness DXE in the ADSP-21489 Cycle
Accurate Simulator. The debugger reached the library post-`main()` idle loop,
while the Console contained only application load messages. The original
harness relied on `printf()`, but this simulator setup has no configured
stdout transport; empty Console output is not a test result.

The target harness was changed to publish a global volatile structure
`g_nam_a2_simd_bench_results` for inspection in CCES Expressions. Rebuild and
rerun the isolated Release harness. At completion:
- `magic == 0x4e414d42` marks a complete result block;
- `status == 2` means numerical checks passed; `status == 3` means failure;
- `failure_taps` / `failure_code` identify a failed numerical case;
- `checks_completed` counts passed comparisons (522 expected for harness version 4);
- `cycles[tap_case][kernel][stat]` stores min/average/max cycles per call;
- `checksum` stores the final output checksum.

The exact array index mapping is documented in
[docs/nam/a2-full-sharc-plan.md](docs/nam/a2-full-sharc-plan.md). Do not infer
success from the idle loop alone. The latest harness changes require a fresh
CCES build before loading the DXE.


## Release harness symbols and PrimIO output (24.12.2026)

The Release configuration now retains `-O` and enables `-g` for both C
compiler and assembler. This exposes global benchmark results to the debugger
without switching to the unoptimized Debug configuration. As documented by
ADI, optimized `-g` builds retain global-variable and line debugging, but not
reliable local-variable debugging.

The target harness keeps the volatile
`g_nam_a2_simd_bench_results` block and additionally prints a summary once
after measurements (or once after a numerical failure) using `printf()` and
`fflush(stdout)`. This output is outside the measured loops. For SHARC, CCES
routes stdout through PrimIO: the simulator debug session must service the
`__primIO` breakpoint. The user-facing runtime output is in the CCES Console
view. A missing PrimIO breakpoint/output does not invalidate the memory result
block.


## Paired-ASM numerical failure and loop-count correction (24.12.2026)

The first Release simulator run reached the harness failure path and PrimIO
reported `status=3`, `failure_taps=6`, `failure_code=2`, `checks_completed=0`. The
8-output ASM wrapper disagreed with its scalar oracle before benchmarking;
zero cycle fields are expected. Source inspection found that the pipelined
SHARC DO loop had `R1 = R1 - 1` before loading LCNTR. The HX reference uses
`LCNTR=N` for N dot-product terms: the DO body handles N-1 terms and the
post-loop MAC consumes the final prefetched term. The decrement was removed,
so LCNTR receives `taps * 8` directly. This correction still requires a fresh
CCES Release build and Cycle Accurate Simulator run; do not treat it as
numerically verified until both 6- and 15-tap cases pass.


## Paired-ASM follow-up diagnostics (24.12.2026)

The owner reran the Release simulator after removing the pre-loop LCNTR
count decrement; 6-tap still fails with `failure_code=2` and zero completed
checks. The decrement change is therefore not a confirmed root-cause fix.
Harness result version 2 adds `failure_index`, `failure_expected` and
`failure_actual`. For code 2, the output pair is index / 2 and the lane is
index % 2. Rebuild and use these values to localize the first mismatch before
further assembly changes. The candidate remains numerically unverified.


## Paired-ASM lane diagnostic update (24.12.2026)

The owner ran result-version-2 Release DXE in the ADSP-21489 Cycle Accurate Simulator. It reports `status=3`, `failure_taps=6`, `failure_code=2`, `checks_completed=0`. The first mismatch is output channel 3: pair 1, PEy lane; expected `-0.614656`, actual `-0.560906`. The candidate remains numerically unverified and no cycles were measured.

Inspection against the pinned HX assembly found that HX ends its pipelined dot product with a standalone `F8 = F8 + F12` drain. The candidate's final instruction also issued a new multiply. The tail is now aligned with the HX drain instruction. This is an evidence-based scheduling adjustment, not yet a proven fix. Rebuild the Release harness and rerun both 6- and 15-tap numerical checks before considering performance.


## Build provenance / fresh harness marker (24.12.2026)

The target harness result structure is version 3 with build ID `0x53494d33`. The PrimIO summary prints version/build ID and `failure_index`, `failure_expected`, `failure_actual`; the same diagnostics remain available in Expressions. A fresh harness must show version 3 and build ID 0x53494d33.

The runner does not update the Git checkout. It copies the current checkout into a new staging directory, removes the Debug/Release output directories, and invokes the ADI builder with `-cleanBuild`. It now writes SHA-256 hashes for the checkout inputs, staged source files and Release harness DXE to `build-inputs.txt`, and prints the exact DXE path. In the simulator, load `artifacts/cces-simd-bench/Release/cp100fx_sharc.dxe` from that run's output folder, not the application DXE with the same filename.


## Paired-ASM pipeline initialization and per-check diagnostics (24.12.2026)

The explicit pair ASM initializes F12 to zero after loading the first
broadcast history value and coefficient. This supplies the initial product
that the pipelined MAC adds to the bias on its first iteration; previously F12
could contain stale state. This is the zero-mixin equivalent of the HX
reference's initial mix-in product.

The pipelined load schedule prefetches one history word and one coefficient
pair beyond the accumulated products. The packed weight layout now has a
two-word zero guard after every output pair (pair stride `taps*16+2`), and
the history buffer must have one readable guard word after `taps*8`. The
weight packer and conv8 wrapper use the padded stride. Production callers
must allocate the history guard as well.

The target harness is version 4 / build ID `0x53494d34`. It prints the
single-product PEx/PEy checks, each direct pair's two lanes, and each conv8
output channel for 6 and 15 taps. Direct pair checks precede wrapper checks;
all 256 wrapper iterations per tap case print a PASS line, with channel-level
values printed on the first iteration. Expected successful count: 522 grouped
checks. Cycle measurements remain after all correctness checks and outside
the printf/PrimIO output path.


## Target harness PM pointer qualifier correction (24.12.2026)

The first CCES Release harness build for version 4 exposed a C address-space
type mismatch in `check_direct_pair()`: a pair-weight pointer was declared as
generic `const float *`, but the ASM kernel API requires `const float pm *`.
The harness now retains the PM qualifier in its local pair-weight pointers,
including the scalar oracle and initialization helper. This is a compile-time
type correction only; no kernel instructions or benchmark layout changed.
The build stopped before producing the harness DXE, so no simulator result
exists yet. The separate `ea2547` MODE1 anomaly warning is not the cause.
Version 4 / build ID `0x53494d34` and 522 expected grouped checks remain
unchanged.


## Harness phase-level logging (24.12.2026)

After the owner observed hundreds of repetitive conv8 PASS lines, target
harness logging was reduced to method-level summaries: single-MAC (2 lanes),
direct-pair (4 pairs / 8 lanes), and conv8 (256 iterations / 2,048 channel
comparisons), once per tap count. Detailed numerical values are emitted only
on failure. The four benchmark methods now have START/DONE markers per tap
count. Each benchmark report still runs 9 × 4,096 calls; a START marker with
no corresponding DONE means the simulator is still inside that method's
measurement/report routine. No kernel workload or version-4 result layout
was changed.


## Short simulator harness profile (24.12.2026)

The paired-ASM target harness was reduced to a fast diagnostic profile after
the owner reported that the previous 9 × 4,096-call benchmark took about an
hour in Release and several hours in Debug. Harness version 5 / build ID
`0x53494d35` performs 4 conv8 correctness repeats per tap count and measures
each method with 3 samples × 32 calls. The expected result is
`checks_completed == 18` (9 grouped checks for each of 6 and 15 taps).
This cuts timed calls by 384× versus version 4. The reported cycle statistics
are useful for an initial comparison, but this short profile is not intended
as a definitive low-noise performance characterization.


## Paired-ASM simulator result and next implementation stage (24.12.2026)

The owner ran harness v5 / build ID `0x53494d35` from the isolated Release
DXE in the ADSP-21489 Cycle Accurate Simulator. Result: `status=2`,
`checks=18`, `failure_taps=0`, `failure_code=0`. All 6- and 15-tap
single-product, direct-pair and eight-output wrapper checks passed.

Measured Release simulator cycles/call (min/average/max were identical):
- 6 taps: scalar pair 140, ASM pair 105; scalar conv8 629, ASM conv8 499.
- 15 taps: scalar pair 284, ASM pair 180; scalar conv8 1,205, ASM conv8 808.

The paired ASM conv8 speedup is 1.26× for 6 taps and 1.49× for 15 taps.
These are isolated convolution-position measurements from the short v5
profile (3 × 32 calls), not complete model or hardware timings.

A2-Full has 21 six-tap and 2 fifteen-tap convolution layers. Applying the
measured conv8 costs gives an estimated 12,095 cycles/sample for convolution
alone (12,095 × 32 = 387,040 cycles/block), versus a raw deadline of 9,216
cycles/sample / 294,912 cycles per 32-frame block. Thus convolution alone
would consume 131.2% of the deadline; at least 23.8% further convolution
reduction is needed even under the unrealistic assumption of zero cost for
residual, head, activations, ring management and audio callback. A planning
example reserving 20% of the deadline for non-convolution work leaves 7,373
cycles/sample for all convolutions. This is a target proposal, not a measured
budget. Full derivation and detailed plan are in
[docs/nam/a2-full-sharc-plan.md](docs/nam/a2-full-sharc-plan.md).

Next: establish a longer microkernel measurement baseline; design the final
internal-SRAM/PM-DM layout and avoid redundant full weight copies; implement
one complete dilation-aware streaming layer with fused residual and next-ring
write; scale to 23 layers and head; validate full-model parity and memory;
then measure the complete 32-frame callback under DMA load. Do not integrate
the current isolated conv8 wrapper directly into the audio callback. Keep
SPORT/DMA/SRU and block size unchanged until full-model correctness and
worst-case timing pass.


## A2-Full streaming layer handoff (24.12.2026)

- Active branch: `feature/nam-a2-full-streaming`, created from the published `dev` baseline. The previously discussed `feature/nam-a2-simd` name was not present as a published remote branch when this work started.
- Added `nam_a2_stream_layer_process8()` and host test `test_a2_stream_layer.c`; Makefile includes the new test target. It is a C pair-major baseline with direct dilation-aware ring reads, not yet a PEx/PEy kernel.
- The new test covers 6 taps/dilation 3 and 15 taps/dilation 13, repeated ring wraps, residual output, activation sum and final-layer no-residual mode. **Not run yet**: no host/UBSan, CCES, simulator or board result is claimed.
- A dedicated CCES target harness is now added at `sharc-cces/tests/nam/target/nam_a2_stream_layer_bench.c`; `run-nam-tests.ps1` stages it as an isolated project and builds Debug/Release DXEs. Neither the updated runner nor this new target harness has yet been run by the owner. Only after simulator parity and Release map inspection should the strided SIMD kernel and multi-layer integration proceed.
- Confirmed independent baseline: paired ASM harness v5 passed 18/18 grouped checks in the simulator; Release conv8 measured 499/808 cycles for 6/15 taps. The extrapolated convolution-only A2-Full cost remains 12,095 cycles/sample (131.2% of raw 9,216-cycle budget), so real-time closure is not achieved.
- The complete layer is not integrated into `nam_a2_scalar_process_block()`, the 23-layer production path or the audio callback. Existing SPORT/DMA/SRU and 32-frame audio architecture remain unchanged.


## Local CCES test workflow for the streaming layer (24.12.2026)

The existing Windows runner `run-nam-tests.ps1` is extended. It still runs
host C/Python tests and UBSan, builds the full CCES application in
Debug/Release, and now also builds an isolated streaming-layer harness in
Debug/Release. The Release DXE is published at:

`../SHARC-NAM-tests/<run-id>/artifacts/cces-stream-layer/Release/cp100fx_sharc.dxe`

The harness tests both supported convolution shapes (6 taps/dilation 3 and
15 taps/dilation 13), repeated ring wrap, residual and final-layer modes,
activation accumulation and history progression. It reports cycles/sample
for the layer. It does not call the audio callback or touch SPORT/DMA/SRU.

Owner workflow:
1. Checkout `feature/nam-a2-full-streaming` and run
   `.\run-nam-tests.ps1` from the repository root.
2. Open the generated Release DXE in CCES and select the ADSP-21489 Cycle
   Accurate Simulator.
3. Run to completion and send the full console output. If stdout is absent,
   inspect `g_nam_a2_stream_layer_results` in Expressions/Memory and send
   all fields, including `magic`, `status`, `checks_completed`, failure
   fields and both cycle rows.
4. DXE build success alone is not a target test pass. Require
   `magic=0x4e415354` and `status=2`, then review numerical output and
   cycle data before proceeding.

The runner has not yet been executed against this change; no CCES build or
simulator result is claimed here.


## Streaming-layer simulator result and next optimization (24.12.2026)

Owner-run Release DXE result: PASS in ADSP-21489 Cycle Accurate Simulator.
- 6 taps / dilation 3: 60 frames, PASS.
- 15 taps / dilation 13: 561 frames, PASS.
- 5,589 comparisons; \`magic=0x4e415354\`, \`status=2\`, \`failure_code=0\`.
- 1,075 cycles/sample for 6 taps; 2,089 cycles/sample for 15 taps.

For 21 × 6-tap + 2 × 15-tap layers, isolated layer-only projection:
\`21*1075 + 2*2089 = 26,753 cycles/sample\`, approximately 2.90× the 9,216-cycle raw sample budget. This excludes head and audio callback/I/O costs and is not a full-model measurement. The C implementation is a validated correctness baseline, not real-time ready.

Next task: implement a direct-ring, dilation-aware PEx/PEy pair convolution kernel. It must process 8 contiguous input channels per tap and advance between tap columns by dilation with ring wrap, without a gathered history buffer. Keep the C path as fallback. Extend target tests for C-vs-ASM numerical parity, activation sums, history/write position, MODE1 restoration and cycles/sample. Do not change audio callback, SPORT/DMA/SRU or block size.


## Dilation-aware ring SIMD kernel preparation (24.12.2026)

The current branch now contains `nam_a2_simd_pair_asm_ring_conv8()`, a
separate PEx/PEy convolution backend for dilation-aware circular history.
The outer C loop advances the ring column by dilation with wrap; each inner
pair MAC consumes exactly eight input channels and drains its final product
without a ninth speculative history/weight read. It uses pair-major PM weights
and DM bias/output. The existing complete C layer remains unchanged and is
still the fallback.

Target harness build ID is `0x53545232` (result structure version 2). It
compares the ring kernel's raw convolution output against the independent
scalar oracle on every frame of the 6/3 and 15/13 cases, in addition to the
existing C-layer output, activation-sum, history and write-position checks.
It reports ring-kernel cycles/call separately from C-layer cycles/sample.

**Pending owner validation:** run the updated `run-nam-tests.ps1`, inspect
CCES Debug/Release build output and the generated Release listing, then run
the new Release DXE in the ADSP-21489 Cycle Accurate Simulator. In particular,
verify the 8-lane numerical parity, final-column wrap, MODE1 restoration and
cycle profile. No CCES build or simulator run is claimed here. Do not integrate
this backend into the production layer or audio callback until the target
parity gate passes.


## HX-style A2-Full pipeline port (25.12.2026)

The owner explicitly approved adapting the GPL-3.0 implementation techniques and
code from [nocaseguy/hx-stomp-nam](https://github.com/nocaseguy/hx-stomp-nam).
The SHARC repository now carries the upstream GPL-3.0-only license and
third-party attribution.

Added:
- `sharc-cces/experiments/nam/nam_a2_full_pipeline.asm`: complete HX two-PE
  pipeline source, retaining special dilated-ring geometry, continuous
  circular-DAG tap reads, paired PEx/PEy convolution and residual 1x1,
  residual writes directly into the next layer ring, activation accumulation
  and the 16-tap head.
- `sharc-cces/source/nam/tools/nam_a2_full_pack.py`: pair-major weights,
  layer metadata, opposite-bank ring/weight placement and segmented N2P1 image.
- `sharc-cces/tests/nam/test_nam_a2_full_pack.py`: host invariants for ring
  mapping, pair order, non-overlap, bank separation and N2P1 CRC.

The assembly is intentionally outside the CCES source root: it retains HX
fixed addresses (`MODEL=0xC0100`, scratch `0xC0000`, code `0x8C200`) and
the current CP100FX LDF does not yet reserve/map the complete sections. It is
not linked into the application or called from audio.

N2P1 is an experimental segmented image. The current target loader still accepts
N2 v1 Core-order payloads only. No CCES assembler/linker, Release map, target
parity or cycle result is claimed for this port. The C reference and validated
C streaming layer remain the correctness oracles.

The earlier `nam_a2_simd_pair_asm_ring_conv8()` architecture is rejected for
production: owner-run results showed it slower than the complete C layer.
Do not continue optimizing that per-tap helper.

Next gates:
1. create an isolated ADSP-21489 LDF for pipeline code, scratch/model table,
   PM weights and DM rings; verify the Release map and dual-access banks;
2. validate assembly compatibility and inspect the generated listing;
3. add an allocation-free N2P1 target loader or proven runtime repacker;
4. build a complete 23-layer target harness with long-wrap/reset/output/head
   parity, MODE1 checks and cycles/sample;
5. integrate only after numerical, memory and deadline gates pass. Keep
   SPORT/DMA/SRU and block size unchanged.


## HX-style full-pipeline build boundary (25.12.2026)

The first owner-run CCES 2.12.1 build showed that the root source entry in
`sharc-cces/.cproject` recursively included `experiments/` in both Debug
and Release. Consequently, the experimental
`nam_a2_full_pipeline.asm` was assembled by both the application and
streaming-layer harness builds and failed on upstream syntax not accepted by
`easm21k` (`.equ`, section/data declarations and loop syntax). The README's
earlier statement that being outside `source/` excluded the file was wrong.

Both default configurations now explicitly exclude `experiments`; a host
test checks this project invariant. This restores isolation of the existing
C streaming-layer harness from the experimental full pipeline. It does not
validate or fix the ASM source. The next ASM milestone must use a dedicated
CCES project and ADSP-21489 LDF, port the assembler syntax, inspect the
listing and Release map, then run its own target parity harness. Do not
re-enable the source in the default project before those gates pass.

## Owner-run host validation follow-up (25.12.2026)

The owner ran `run-nam-tests.ps1` on the current branch. All five compiled C host
test executables passed: reference, N2 loader, scalar, SIMD and streaming-layer.
The Python suite ran 16 tests; 15 passed and
`test_pair_packing_order_and_padding` errored while unpacking
`nam_a2_full_pack._layers(..., simd=True)`. The packer returns four values:
`((blocks, pres), head, head_bias, scale)`; the test incorrectly expected five
top-level values. The same Python error caused both Host clean test and Host
UBSan targets to exit non-zero. The C executables in the UBSan target completed
successfully before the Python suite failed, but the complete UBSan target is
not a pass.

The test now unpacks the four-value structure, and the packer docstring
explicitly describes the SIMD return shape. This is a test/API contract
correction; the packing algorithm and model layout are unchanged. The corrected
host suite and UBSan run still require a fresh owner-run.

The supplied report confirms the application Debug DXE was created
successfully. CCES emitted two non-fatal `ea2547` warnings for the MODE1
register-write latency anomaly in generated assembly from `nam_a2_simd.c`.
The supplied text ends at the start of the application Release build, so no
Release or streaming-harness build result is inferred from this report.


## Owner-run validation after packer test fix (25.12.2026)

The owner reran `run-nam-tests.ps1` on commit `edb576c` (run
`20261225_003942`). The report confirms:

- Host clean test: PASS (C and Python NAM tests).
- Host UBSan: PASS.
- CCES application Debug and Release: both PASS; DXEs created.
- CCES streaming-layer harness Debug and Release: both PASS; DXEs created.
- Target streaming-layer simulator: BUILT_NOT_RUN. The standalone DXEs
  still require a manual Release run in the ADSP-21489 Cycle Accurate Simulator.

This closes the previously reported Python unpacking failure and confirms the
corrected host suite and complete UBSan target. It also confirms the default
application and streaming harness build in both configurations with the
experimental `experiments/` tree excluded. It does not validate the experimental
full-pipeline ASM, full-model numerical parity, Release linker memory fit or
cycles/sample. Do not infer a simulator pass from DXE creation.


## Owner-run streaming-layer simulator v2 result (25.12.2026)

The owner ran the Release standalone streaming-layer DXE from run
`20261225_003942` in the ADSP-21489 Cycle Accurate Simulator. The fresh
harness reports:

```text
CHECK streaming_layer taps=6 dilation=3 PASS frames=60 (C layer + ring SIMD parity, wrap)
CHECK streaming_layer taps=15 dilation=13 PASS frames=561 (C layer + ring SIMD parity, wrap)
magic=0x4e415354 build_id=0x53545232 version=2 status=2 checks=11178
failure_taps=0 dilation=0 code=0 frame=0 channel=0 expected=0 actual=0
cycles C-layer taps=6 min=1075 avg=1075 max=1075 cycles/sample
cycles C-layer taps=15 min=2089 avg=2089 max=2089 cycles/sample
cycles ring-SIMD taps=6 min=1482 avg=1482 max=1482 cycles/call
cycles ring-SIMD taps=15 min=3508 avg=3508 max=3508 cycles/call
checksum=0.852568375
A2 streaming-layer target tests: PASS
```

This supersedes the earlier v1-only target-harness status: v2 numerical
validation and ring-wrap parity passed, including 11,178 checks and the
MODE1-preservation guard. The C complete-layer measurements remain 1,075 and
2,089 cycles/sample for the 6/3 and 15/13 cases.

The ring-SIMD numbers are isolated convolution-call measurements, not
like-for-like complete-layer measurements. Even so, the convolution call
alone costs 1,482 / 3,508 cycles, exceeding the corresponding complete C
layer at 1,075 / 2,089 cycles. The per-tap ring-SIMD implementation is
therefore rejected as a production optimization and must not be integrated
into the layer or audio path. Retain the C layer as the correctness baseline.

This result does not validate the separate HX-style continuous full-pipeline
ASM, a complete 23-layer model, Release linker memory fit, physical-hardware
timing or the 9,216-cycle/sample deadline. The C-only topology projection
remains 26,753 cycles/sample before head/dispatch/audio overhead. Continue
with the isolated ADSP-21489 CCES/LDF port of the continuous pipeline and
require full-model numerical, memory-map and deadline gates before integration.

## CCES assembler pass and Block 0 alias correction (25.12.2026)

Owner-run Debug build confirms that `nam_a2_full_pipeline.asm` assembles
successfully with CCES 2.12.1: zero assembler errors and two non-fatal
debug-symbol boundary warnings for `_nam_process` and `_nam_reset`.
The linker then reported that `mem_nam_code` overlaps `mem_block0_sw16`.
These are not independent physical memories: the Block 0 48-bit PM and 16-bit
SW address ranges are aliases of the same RAM. The original LDF reserved
almost the entire 48-bit range for NAM while also exposing an overlapping
SW16 range to default code sections.

The isolated LDF now bounds `mem_nam_code` to `0x8C200..0x8C7FF` (1,536
48-bit words) and moves the start of the corresponding SW16 alias region to
`0x125800`. This is an initial bounded reservation sized with margin for the
current ASM source; the linker must still confirm that the code fits and that
the remaining default sections fit. No successful link or Release memory fit
is claimed until the owner reruns the dedicated project.

## Dedicated A2-Full pipeline Debug/Release build pass (25.12.2026)

Owner confirms that the isolated `nam_a2_full_pipeline` CCES project now
builds successfully in both Debug and Release after the Block 0 PM/SW16 alias
reservation was corrected. The ASM source assembles with zero errors; the two
function-boundary diagnostics are non-fatal debug/profiling warnings.

This closes only the assembler and linker build gate. The next required input
is the **Release linker map** (and generated listing): verify actual code size
against the 1,536-word `mem_nam_code` reservation, PM/DM bank placement and
aliases, scratch/model/ring/weight sections, stack/heap, DMA reservations,
alignment and fragmentation. A successful link alone is not proof of final
internal-SRAM fit, numerical parity, or the 9,216-cycle/sample deadline.


## HX memory placement correction after first Release map (25.12.2026)

Compared actual HX `tools/sharc/nam_pack.py::place()` and `src/sharc/nam_a2_simd.asm` against the CP100FX packer and isolated LDF. Keep both original 32K hot pools in physical Blocks 1/3, each layer's ring and weights opposite; Block 2 scratch and MODEL. Calculated usage is 30,218 words in Block 1 and 32,586 in Block 3, excluding MODEL/scratch. The MODEL extent is 568 header/table words plus 128 head-ring words, not 420. The first owner map had X=0xC0003, so _NAM_N now includes a retained padding word (expected X=0xC0004, AL=0xC000C). Both pools are fully reserved NO_INIT; C runtime uses two upper Block 1 8K ranges. See `sharc-cces/experiments/nam/README.md` for exact ranges and comparison. No data is loaded by idle main; no production memory-fit or timing claim. New Release map must confirm these reservations before proceeding to full-pipeline harness. Existing tests are updated for the changed layout, not rerun by the assistant.


## HX-style isolated Release map confirmation (25.12.2026)

Owner supplied `nam_a2_full_pipeline.map(1).xml` for the updated dedicated project (branch includes `4bc1126`). Parsed actual linker regions and symbols: `mem_nam_code` 187/1536 NW words at 0x8C200; both NO_INIT hot pools fully reserved at 0xB2000..0xB9FFF and 0xE0000..0xE7FFF; MODEL 696 words at 0xC0100..0xC03B7; scratch 198/256 words, X=0xC0004, AL=0xC000C. Stack bounds 0xBA068..0xBBFFE, heap bounds 0xBC000..0xBDFFE, both outside hot pools. Block 2 remainder 0xC03B8..0xC7FFF is empty (31,816 words); no external memory used. This confirms the isolated linker-reservation/alignment gate, not populated weights, execution or production SRAM fit. Proceed directly to data supply and full-pipeline harness; request a fresh map only after changes that affect placement. Do not rerun idle probe or old tests.


## Isolated full-pipeline harness (25.12.2026)

Added the deterministic N2P1 fixture generator, strict isolated word loader, CCES ABI bridge, and full 23-layer target harness. Fixture data and ABI save area occupy previously free Block 2 remainder; confirmed hot pools and scratch/MODEL addresses remain unchanged. The generator calls the existing packer and evaluates a separate chronological Core-order oracle. Long run 1280 samples, snapshots at 32-frame boundaries, reset/replay with 1+7+24-frame calls, MODE1 checks, and EMUCLK block timing. The bridge masks interrupts and is not production-ready or reentrant. No local CCES build/simulator run claimed; owner instructions and diagnostics in experiments/nam/README.md. Generated header is ignored. Do not repeat closed tests or idle map run.


## Full-pipeline first Release build: loader identifier fix (25.12.2026)

Owner build compiled main.c and assembled nam_pipeline_abi.asm (0 errors, warnings ea2547 twice for MODE1 write latency with external accesses and ea1121 twice for missing debug ending labels). First loader error cc0018 at `static int bank(...)` is consistent with the CCES reserved identifier `bank`; subsequent parser errors cascade from that declaration. Rename helper and all three call sites to `nam_hot_pool_id`. No change to loader semantics, fixture, ASM, LDF or ABI. The warning paths use internal RAM; leave warnings recorded rather than change the already-assembled bridge at this stage. Owner reruns only incremental isolated Release build, then simulator if link succeeds. No new build/run claimed.


## Full A2-Full pipeline target PASS (25.12.2026)

Owner-run dedicated Release DXE in ADSP-21489 Cycle Accurate Simulator, branch including `841d616`:

```text
NAM A2 full-pipeline target test
magic=0x4e414d46 build_id=0x46554c31 status=2 stage=6 checks=17444
failure_code=0 frame=1256 layer=0 channel=0 expected=0 actual=0 max_error=1.19209289e-07
MODE1 before=0x01011800 after=0x01011800
blocks=40 cycles/block min=263084 avg=263084 max=263099
cycles/sample min=8221 avg=8221 max=8222 (32-frame call, wrapper included)
A2 full-pipeline target test: PASS
```

The isolated full 23-layer/8-channel continuous HX-style kernel, N2P1 fixture
load, ring reset, independent chronological oracle output/activation parity,
1280-frame long-wrap, reset/replay with 1+7+24-frame calls and MODE1 checks
passed. Total 2560 processed frames, 17444 checks. Max absolute error
1.19209289e-7. The measured 32-frame calls include the ABI bridge; no model
loading, reset, comparison or console output is included in the cycle count.

Raw budget: 9216 cycles/sample = 294912 cycles/32-frame block. Worst measured
block 263099 leaves 31813 cycles/block (994.15625 cycles/sample, 10.79%).
Average 263084/32 = 8221.375 cycles/sample, approximately 0.95% above the
reported HX reference 8144 cycles/sample on ADSP-21469. This comparison is
indicative across different processors/measurement conditions, not a
controlled benchmark. These are isolated simulator measurements with a
synthetic model and interrupts masked by the test bridge; not a production
audio callback deadline guarantee, physical-board measurement or validation
of arbitrary trained models.

Close the isolated full-pipeline numerical and cycle test gates. Do not
repeat fixture generation, old kernels, idle probe or this target test
without a relevant code change or a concrete failure. Obtain the already
generated Release map from the passing harness (no new run required) to
record actual fixture/ABI/code/stack placement. Next work is production
memory planning, interrupt/ABI policy and N2P1 model-loading integration,
including STM32 compatibility, then end-to-end audio-path deadline
validation. Keep the existing audio block size and SPORT/DMA/SRU unchanged.
Production memory fit and real-time deadline remain open; PR #5 stays draft.


## Passing full-pipeline Release map (25.12.2026)

Owner supplied `nam_a2_full_pipeline.map(2).xml` for the successful
build_id=0x46554c31 run. Actual linker allocation:

| Region | Address range | Word width | Used/reserved | Free |
| --- | --- | --- | ---: | ---: |
| NAM code | 0x8C200..0x8C7FF | 48 | 549 | 987 |
| Block 0 SW code | 0x125800..0x13BFFF | 16 | 11130 | 81030 |
| NAM pool 1 | 0xB2000..0xB9FFF | 32 | 32768 | 0 |
| Block 1 data/stack | 0xBA000..0xBBFFF | 32 | 8192 | 0 |
| Block 1 heap | 0xBC000..0xBDFFF | 32 | 8192 | 0 |
| Scratch | 0xC0000..0xC00FF | 32 | 198 | 58 |
| MODEL | 0xC0100..0xC03B7 | 32 | 696 | 0 |
| Block 2 remainder | 0xC03B8..0xC7FFF | 32 | 22611 | 9205 |
| NAM pool 3 | 0xE0000..0xE7FFF | 32 | 32768 | 0 |

Original kernel 187 NW words, ABI bridge 362 NW words. X=0xC0004,
AL=0xC000C remain even. N2P1 image 12639 words at 0xC03B8;
input 1280 at 0xC3518, expected output 1280 at 0xC3A18,
expected activations 7360 at 0xC3F18, ABI save 51 at 0xC5BD8.
Fixture/ABI section is 22610 words plus one alignment word in the region.
Stack bounds 0xBA478..0xBBFFE (ldf_stack_length=7046 words);
heap bounds 0xBC000..0xBDFFE (ldf_heap_length=8190 words). These are
reserved bounds, not measured high-water usage. Both external regions
are unused. Hot pools are reserved in full, not filled to capacity;
actual fixed topology uses 30218 and 32586 words respectively.

Removing 9920 words of test input/oracle data while retaining an
N2P1-sized staging buffer releases 38.75 KiB, yielding nominal
19125 words (74.71 KiB) in Block 2 remainder before new runtime
allocations and alignment. The passing map closes the isolated harness
memory gate; it does not establish production memory fit, ISR safety,
DMA bank contention or real-time deadline. No source or LDF change.
Next: inspect actual production SHARC LDF/runtime and corresponding STM32
model transport; plan reservations, staging, IRQ/ABI and integration.
Do not rerun this test or request this map again absent relevant changes.
