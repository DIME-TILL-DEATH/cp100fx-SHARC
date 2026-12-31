# Инструкции AI-агенту: CP100FX SHARC

Контекст активной задачи текущей ветки — [Handoff.md](Handoff.md), общий план развития — [ROADMAP.md](ROADMAP.md). Постоянные технические сведения — в docs. Не дублировать историю профилей в инструкциях.

## Начало работы

1. Прочитать этот файл и [Handoff.md](Handoff.md).
2. Использовать [docs/README.md](docs/README.md) как индекс постоянной технической документации.
3. Перед изменением поведения изучить соответствующие исходники и связанные реализации STM32.

## Ведение Handoff

- Handoff.md — краткий контекст выполнения текущей задачи именно в рабочей ветке: цель, текущий статус, важные ограничения, блокеры и ближайший незавершённый шаг.
- В dev, пока нет активной задачи, оставить только статус ожидания интеграции feature-веток; не переносить в него их рабочие журналы и не начинать работы самостоятельно.
- При начале новой задачи в новой ветке заменить унаследованный Handoff её собственным контекстом. При завершении задачи перенести долговременные результаты и решения в соответствующую техническую документацию и/или ROADMAP; очистить устаревший рабочий контекст при интеграции.
- Обновлять Handoff заменой устаревшего текста, а не дописыванием хронологии. Держать минимальным для продолжения работы (обычно несколько коротких пунктов). Не дублировать AGENTS, ROADMAP, технические отчёты, логи, замеры и историю коммитов: давать ссылки на них по необходимости.

## Архитектура

CP100FX состоит из STM32F405 (управление устройством и периферией), ADSP-21489 SHARC (цифровая обработка аудио) и AK4621 (стерео ADC/DAC).

Базовый физический аудиотракт DEV_BOARD PN_EB_V1A подтверждён владельцем на реальном устройстве: после запуска SHARC из CCES в standalone-режиме и прошивки соответствующей STM32 firmware звук слышен на выходе наушников.

SHARC использует SPORT3 RX/DMA для приёма ADC-потока и SPORT0 TX/DMA для передачи в DAC. SRU маршрутизирует данные и тактовые сигналы между SPORT/PCG и DAI pins. DMA переносит данные между SPORT и памятью. Текущий базовый sample path применяет master/expression gain и не является bit-exact bypass.

## Аппаратные варианты

В `sharc-cces/source/config.h` выбирается ровно один вариант: `MONO_MODEL`, `STEREO_MODEL` или `DEV_BOARD`. Если явно не задан другой вариант, bring-up configuration использует DEV_BOARD. Одновременный выбор нескольких вариантов должен приводить к compile-time error.

DEV_BOARD соответствует схеме Pangea PN-2 Evaluation Board PN_EB_V1A:
- CLKIN 25 MHz;
- MCLK DAI_P08, BICK DAI_P06, LRCK DAI_P09;
- ADC SDTO DAI_P10 → SPORT3 RX;
- SPORT0 TX → DAI_P20 → DAC SDTI;
- MCLKI AK4621 связан с DAI_P08 перемычкой XP2 pin 30 ↔ pin 43;
- BICK/LRCK идут через RN11, serial data — через RN12.

Полная таблица: [docs/board-pinout.md](docs/board-pinout.md).

MONO_MODEL сверен с PN_FX_V2B_Mod01 по CLKIN, аудио, SPI и READY. Для STEREO сохраняется старый LDR в STM32.

## Карта исходников

- `config.h` — board selector, clocks, frame/slot settings.
- `cp100fx_app.c` — startup и audio callback. Новые имена файлов без префикса cp100fx_.
- `board/` — platform, SRU и SPIA DMA.
- `control/` — wire.h, регистры и автомат обмена.
- `memory/` — SDRAM и защита конфигураций.
- `audio/` — SPORT, ISR, gain и измерители.
- `dsp/dsp_chain.c` и `modules/nam/nam.c` — цепочка и NAM lifecycle; новые модули в source/modules/<name>/, периферийные драйверы в source/board/. FIR обслуживает modules/ir через board/fira, без специальных вызовов из Audio ISR.

- `sharc-cces/source/modules/nam/` — весь NAM runtime; `pipeline/` содержит рабочий ASM, loader и opt-in сравнения, `reference/` — C oracle/scalar/N2 v1 вне всех сборок CCES; `fixtures/` — локальные заголовки для opt-in тестов.
- `tools/` в корне репозитория — host converters, packer, генераторы fixture и проверка MAP; не помещать инструменты в source.
- `sharc-cces/tests/` — host unit tests; не подтверждают периферию или работу на плате.

## Связь с STM32

STM32 firmware находится в [pangaea_cp100fx](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx).

DEV_BOARD и MONO используют [парный запуск](docs/sharc-dsp.md). При старте STM32 загружает LDR один раз. Через 64 аудиоблока SHARC готовит SPI и опускает READY. STM32 проверяет INFO и пишет MASTER.PARAMS без чтения. На холодном старте оба уровня 127. Для отладки перезапускать только SHARC через CCES с сохранением последней пары в STM32. Синхронизировать изменения в обоих репозиториях.

## Правила разработки

- Не переносить pin map между платами без схемы.
- Различать факты исходника, расчёты и результаты, сообщённые владельцем.
- Не утверждать, что build/test/flash выполнены, если они не выполнялись.
- Не менять shared protocol или clock ownership только на одной стороне.
- Обновлять постоянную документацию вместе с изменениями поведения.
- Объединять связанные изменения в содержательные коммиты; не создавать коммит на каждый малый шаг.
- **Не просить пользователя присылать фрагменты исходников, объявления, функции или списки operand/clobber из файлов репозитория.** Сначала самостоятельно открыть актуальную версию нужного файла в рабочей ветке GitHub и изучить связанный код. Просить пользователя о данных допустимо только для локальных артефактов, которые отсутствуют в репозитории и недоступны инструментам (например, локальные логи сборки, generated assembly, simulator output или настройки конкретного CCES workspace).
- Если пользователь уже сообщил результат локальной команды или теста, использовать его как входные данные и не просить повторно то, что можно проверить по репозиторию.

## Авторитетные источники

- [ADSP-214xx Hardware Reference Manual](https://www.analog.com/media/en/dsp-documentation/processor-manuals/adsp-214xx_hwr_rev1.1.pdf?isDownload=true)
- [AK4621EF datasheet](https://www.akm.com/content/dam/documents/products/audio/audio-codec/ak4621ef/ak4621ef-en-datasheet.pdf)
- [ADI EE-243: Expert DAI](https://www.analog.com/media/en/technical-documentation/application-notes/EE243_rev7.pdf?isDownload=true)
- CCES-installed Example Browser/BSP and headers for the exact CCES version.

## NAM и real-time

- Folded-only A2-Full в штатных сборках; baseline/scheduled только opt-in comparison. Сохранять GPL attribution, N2P1, автоматическую folded-подготовку после load и обязательный reset. [ABI и численная точность](docs/nam/trained-abi.md).
- Один невложенный Audio ISR, остальные задачи polling, необязательный LED timer может быть отложен/пропущен. Никакого SPI, аллокаций, JSON, подготовки модели или конкурирующего NAM вызова в ISR. Сохранять IRQ mask raw ASM.
- [Audio instrumentation](docs/nam/audio-isr.md) постоянно включена, snapshot/reset из foreground. Планировать нагрузку по измеренному пику с резервом, не по симулятору. Сохранять SPORT/DMA/SRU и 32 frames.
- [Memory layout](docs/nam/production-memory.md): горячие данные NAM, DMA и компактных FX — SRAM; SDRAM — cold staging и отдельный внешний пул после полного стартового теста на DEV_BOARD. По решению владельца длинные буферы пространственных эффектов (Early Reflections, Delay, Reverb, включая Spring) размещать во внешней SDRAM, поскольку внутренняя память DSP приоритетно отведена NAM. Компактные управляющие структуры и короткие истории оставлять в SRAM в пределах MAP-бюджета; измерять фактическую стоимость SDRAM на плате. Аллокации только foreground, без доступа к payload из менеджера. Другие платы требуют собственной квалификации. Не переносить выводы горячего рестарта SRAM на SDRAM.
- Сохранять host oracle, converter/packer, loader/memory, comparison, audio/protocol и telemetry regression. Не восстанавливать закрытые одноразовые профили/runner и статические оценки без конкретной причины; ранние результаты доступны по pinned history.

- [DSP module framework](docs/dsp-module-framework.md): fixed in-place float blocks, no allocation/reorder; single-word requests applied by ISR at block boundary. NAM hard-off releases CPU; dry monitor does not. Runtime re-enable warms live input inside normal audio blocks, never calls raw reset in foreground while DMA active.

## Independent effect library

Develop new unintegrated effects in isolated research branches; there is no effect-library in the consolidated branch. Once an effect is integrated with owner authorization, move its algorithm into its native context-based module under source/modules/<name>/; remove its standalone library implementation and build entries. Keep private pure/common helpers within each independent build; frozen reference APIs belong in host-only tests, not in the live library. EQ, Master EQ, Chorus, Flanger, Phaser, Tremolo, Resonance Filter, Noise Gate, Compressor, Preamp, Power Amp and Early Reflections are native modules. Early Reflections is a stereo spatial module, not a compact FX slot; keep typed metadata and FIR state in SRAM and provide two caller-owned 16384-word rings from qualified external memory. Owner approved external spatial buffers for production as well as TestBench; only allocation/admission and slot/DSP3 routing remain separate decisions. Compressor joins the target optimization batch; its DSP3/menu integration remains a separate paired change. Preamp and Power Amp are CLASSIC-only by owner decision, retain their original algorithms and are explicitly excluded from performance optimization. Host regression remains mandatory; current A2-Full and TestBench CCES source entries exclude both CLASSIC-only modules until a CLASSIC graph/build is designed. Do not spend current A2-Full SRAM on the Power Amp bank data. Delay and all six Reverb families are staged in source/modules/spatial and source/modules/spring; see the native integration contract below. CCES source entries must whitelist source and system only, never the project root (local virtualenvs and retired library directories must not be compiled). Use the checked-in TestBench configuration; do not ask the owner to edit compiler defines or reconfigure Release. No production library links, standalone adapters or .c include wrappers. Owner removed standalone Cabinet (native IR/FIRA instead), Presence and Output (future project-specific logic); do not restore these modules from history. No additional effects in Audio ISR, dsp_chain, SPI, NAM or preset architecture without owner authorization. A2-Full has dedicated EQ1 mono and EQ2 stereo plus assignable FX1 mono before NAM and FX2 stereo after IR; RV is reserved without an implementation. No per-effect build flags, fixed effect assignments or singleton histories. All eight non-CLASSIC native FX types retain separate MONO/STEREO callbacks, typed caller-owned contexts, and control-only prepare/apply snapshots. Foreground assignment, shared memory manager and DSP3 mapping unchanged; CPU admission and MAP/target qualification remain pending. See docs/fx-modules.md.

Research index: [docs/legacy_firmware](docs/legacy_firmware/README.md); current decisions: [library-decisions](docs/legacy_firmware/library-decisions.md). Historical design experiments in docs/design are not approved architecture. Maintain the standalone library contract. A2-Full has dedicated EQ1 mono and EQ2 stereo plus assignable FX1 mono before NAM and FX2 stereo after IR; RV is reserved without an implementation. No per-effect build flags, fixed effect assignments or singleton histories. Keep effect type distinct from slot ID and caller-owned instance. All compact native FX types expose true L-only MONO and STEREO operations with control-only prepare/apply snapshots. Foreground assignment and the shared memory manager are implemented; DSP3 paired mapping implemented; CPU admission and MAP/target qualification remain pending. Do not fake mono by running stereo or reserve maximum-size histories in each slot by default. See docs/fx-modules.md.

## A2-Full/A2-Lite module contract — owner decisions

- Every mono audio module consumes the current left plane L only; no L/R selection or downmix in the production mono path. NAM uses L after FX1; IR uses L at its own position. Owner explicitly requires raw L-only Gate threshold and mono chain through NAM. FX2 is stereo. NAM has no R selection now (internal INPUT accepts only zero). Gate gain is applied to the mono NAM output before IR; expand to dual mono only at the first stereo output/processor or at the DAC. Bypass/warmup/fault in the mono chain also use L, never ADC R. Comparative NAM profiling remains separate.
- One common context-based DSP module interface (ops + chain/manager-owned typed state passed as void *) for fixed NAM/IR/Gate and assignable FX alike. No module singleton or mutable global as an instance API. Preserve hardware ownership, NAM assembly ABI, qualified memory sections and state machines; any necessary static backing or hardware diagnostic mirrors are implementation details, not a second source of instance state. The C module migration is implemented. Preserve explicit typed context for loader APIs too. The single fixed NAM assembly engine and FIRA hardware driver remain non-reentrant. Distinct MONO, STEREO and MONO_STEREO operations report their own storage size; choose at binding, never run stereo and discard R for mono.
- Dynamic sharing/reuse of compact effect state/history SRAM between slots is required. Long spatial buffers use the qualified SDRAM pool, not NAM SRAM. Allocate/release only in serialized foreground after ISR quiescence and, where applicable, DMA completion. No allocation, compaction, reset of large state, or waits in Audio ISR. No per-effect build flags, fixed histories for every type, or mandatory second state for switching. Size/align and admit each selected mono/stereo instance; measure actual MAP and real-time cost. The shared bounded SRAM pool is implemented in source/memory/fx_pool.*; one allocation per slot, best-fit gaps across two banks, 2-word alignment, no moving live instances. Use cp100fx_dsp_assign/status/service, with ISR retirement acknowledgement and foreground initialization. Do not bypass the manager. Initial 8704-word arena budget requires target MAP qualification; see docs/fx-modules.md.
- Address controls by slot, local parameter positions uniformly U16; shared type/parameter IDs independent of legacy STM32 preset representation. Do not design around legacy preset storage or require migration of its format; new presets are a later separate task. STM32 owns desired assignments/values; acknowledge assignment and replay after DSP reset, no routine DSP type discovery. Future Console/remote queries are answered by STM32's model, with optional parameter metadata for a generic web editor. Keep wire.h byte-identical to STM32 and update docs/spi-control.md.


## A2-Full extension — dedicated EQ positions

The owner requested dedicated EQ1 and EQ2 and a reserved RV (no reverb in CCES). The approved chain is EQ1 (mono) → FX1 (mono) → NAM → Gate gain (raw ADC L detector) → IR → EQ2 (stereo) → FX2 (stereo) → RV (reserved, no ops) → master/DAC. DSP3 wire slots follow order 0..7; internal nonzero IDs remain allocator keys. EQ1/EQ2 accept only EQ or detach, start empty and allocate from the existing pool on assignment. Resonance Filter is only assignable to mono FX1; host-only stereo oracle remains for regression/research, not A2-Full admission. EQ/Master EQ remain in internal generic FX regression coverage, but the FX menu offers only NONE, Chorus, Flanger, Phaser, Tremolo, and (FX1 only) Resonance Filter. Sidechain always refers to raw ADC input, never a processed signal; only Gate uses it now. Target memory and CPU with both EQs remain to be qualified. DSP3 slot and container contract: docs/spi-control.md.

## Per-effect CPU optimization targets — owner decision (2026-12-31)

The optimization objective is the cost of each individual effect instance, not fitting every effect simultaneously in A2-Full. At the current DEV_BOARD 400 MHz / 48828.125 Hz / 32-frame TestBench deadline of 262144 core cycles, the owner targets modulation effects at no more than 2% (5242 whole cycles), EQs around 1% (~2621 cycles), and reverbs around 5% (~13107 cycles). Apply the per-instance targets to mono and stereo where supported; report both separately. Use the same percentage targets when the block budget differs. Early Reflections may use the reverb target as a working engineering reference, not a separately approved hard limit. No new numerical target has been specified for Compressor, Gate or Delay. Preamp and Power Amp remain CLASSIC-only and excluded from optimization.

Report steady-state and all-phase measured maxima, including transitions and dual-voice processing, separately from mean and foreground setter cost. Aim to bring measured peaks toward the category target, explicitly report transition exceptions rather than hiding them, and preserve the original audio/lifecycle and memory contracts. These are engineering targets, not WCET guarantees or permission to change routing. Reaching a target is not a stopping criterion if further clean, understandable and maintainable optimizations remain; continue those that preserve quality, numerical acceptance and appropriate memory use. Approximation candidates require separate bounded-error validation. Do not trade NAM SRAM for long spatial buffers; retain qualified SDRAM allocation.

Combined ISR testing and resource admission remain separate final qualification for actual supported slot combinations; no requirement that all effect types (or all possible slots) run simultaneously in A2-Full. Do not use an arithmetic sum of isolated peaks as a per-effect optimization pass/fail criterion or infer joint WCET. Batch multiple module improvements in one compile/run and compare against prior reports.

Owner priority update (2026-12-31): all performance reports must state mean and measured peak CPU load as percentages of the full DSP block budget, alongside cycle counts, for mono/stereo and transition phases separately. Immediate compact optimization priority: EQ (including Master EQ), Tremolo and Chorus; focus on these lightweight effects meeting or only slightly exceeding category targets before distributing effort across the remaining compact effects. Continue clean improvements below targets. Accepted Parametric Spring from dev 9123ea4 is already optimized; preserve its math. Hybrid FIRA migration now proceeds in the consolidated working branch; preserve the original 65 benchmark case keys when adding diagnostics.


Owner approved consolidation of all remaining effects and first implementation of shared FIRA resources. Delay and six Reverb families are now staged under source/modules/spatial and source/modules/spring, with all remaining tests/assets in tests/spatial; effect-library is removed. Delay and four legacy reverb families now bind independently allocated external voice rings; TestBench includes spatial and Spring sources via serialized bench-only descriptors. Native ISR-safe runtime ops and graph/DSP3 routing remain pending; Release/Debug/SDRAM still exclude these sources. Use qualified SDRAM for long delay lines and preserve existing test oracles. FIRA/IIRA use one mutually exclusive hardware domain; generic resource request/handle/retirement APIs, only FIRA backend implemented. Tail transition: overlap only with qualified CPU, memory and same-accelerator schedule; otherwise wait for old tail and DMA retirement, no silent fallback or forced cutoff. See docs/design/fira-resource-manager.md. Owner explicitly approved the overlap-or-wait Tail policy. Shared FIRA remains exclusive in production until real scheduling is qualified. TestBench retains original 65 cases and adds spatial and isolated accelerator diagnostics. No merge to dev before target/host qualification.


Owner clarification (2026-12-31): always include the new Parametric Spring and Hybrid Spring in reverb comparison reports, with measured mean and peak CPU % (mono/stereo separately), and explicitly label the accepted Spring math as reference/no further algorithm optimization. Hybrid FIR offload through FIRA remains a resource/pipeline integration task, not a rewrite of the accepted Spring algorithm; distinguish measured CPU FIR reference from estimated or measured accelerated results. If program code space becomes insufficient, first exclude reverb cases and their implementation from the active target benchmark, not merely skip runtime execution; retain host regressions and source. Keep all other effects including Delay, compact FX and fixed NAM/IR/Gate; retain the standalone ER module unless a further space constraint requires review. Use historical measured Spring and other Reverb results with source/build/fixture attribution while excluded. Do not displace NAM SRAM or drop compact optimization coverage to keep reverb cases. Existing 91-case build fits, but SW16 free is only 1956 short words; prepare a compact/Delay-only benchmark profile as needed for the next source-changing pass. Keep original case keys stable and report actual word count. Return to reverb after the compact optimization phase if excluded.


Active Pass 4 TestBench is compact/Delay (Reverb source excluded) with extra Chorus 6/7 candidate cases and bounded-error Tremolo saw candidate. Do not treat either experimental flag as production approval. Restore and verify original Chorus 2/3 hashes before accepting optimized triple path; require same-run parity for 6/7 and target waveform error gate for fast saw. No new timings inferred from host clocks. See [Pass 4](docs/dsp-testbench-pass4.md).

Owner clarification after Pass 6 (2026-12-31): NAM SRAM reservations, hot model/weights, ABI and working buffers are protected; do not reduce, move, or borrow them for other effects. Long spatial rings stay in qualified SDRAM; any short SRAM/DMA staging must fit the existing non-NAM budget with MAP and real-time qualification. ADSP-214xx permits only one FIR/IIR/FFT accelerator at a time (ADI EngineerZone document do9667); do not use IIRA for EQ or other lightweight filters. CPU SIMD/biquad library is independent of IIRA. Preserve FIRA for IR and qualified future wet-only FIR workloads. EQ optimization is complete at the isolated Pass 6 target (C mono, direct SIMD stereo); production integration and live ISR qualification remain pending. Tremolo LFO may use small bounded numerical approximations rather than bit parity; preserve modulation shape/rate/depth, smooth transitions, finite bounded gain and no unintended artifacts. No large new SRAM LUTs or global relaxed floating-point flags.

Owner decision after Pass 6: EQ and Master EQ performance optimization is finished; remove their comparisons and BIQ1 from the active target timing profile, preserve the accepted C mono/direct SIMD stereo implementations and host regression. Production selection and full-chain live IRQ qualification remain separate; no further EQ speed rewrite. The owner explicitly permits optimized Tremolo LFO generation, lower control rates and interpolation; preserve per-sample gain smoothing, phase, waveform shape, edge behavior and lifecycle. Add Phaser and Flanger optimization to the same hardware batches, aiming toward 2% DSP with no NAM memory displacement and no IIRA. Pass 7 tests shared L/R modulation and guarded eight-frame Tremolo segments; see docs/dsp-testbench-pass7.md. All candidates remain TestBench-only pending target measurements.

Owner permits reducing maximum Tremolo LFO frequency if it helps bound peaks. Keep useful ordinary guitar range (~15 Hz max candidate) and consistent Rate/Tap behavior; verify worst-case shaping and phase, not only mean. Before dropping true mono to save program space, audit actual production link (see docs/production-code-budget.md), remove unused benchmark/reference code and unavailable menu shapes first. Preserve FX1 single-channel processing and state, NAM reservations, and FIRA ownership. No source/parameter-limit change from the audit alone.
