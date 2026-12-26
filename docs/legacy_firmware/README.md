# Исследование оригинальной MONO прошивки CP100FX

Исследование завершено в объёме, необходимом для реконструкции характера звучания. Цель не bit-exact parity. Здесь сохранены технические результаты: оригинальные адреса, формулы, таблицы, порядок обработки, аппаратная конфигурация, доказательства и известные неопределённости. Исследовательский код, его тесты и история веток не входят в рабочую базу; архивный тег не требуется.

**Единственная поддерживаемая реализация:** [независимая effect-library](../../sharc-cces/effect-library/README.md) в dev. Для актуальных правил см. [library-decisions.md](library-decisions.md). Исследовательские отчёты описывают оригинальную MONO прошивку и историческую реконструкцию, не текущую архитектуру. Старые пути/команды тестов оставлены только как описание проведённых проверок; запускать следует текущие тесты библиотеки. Старые результаты не квалифицируют dev или реальное устройство.

## Исходные материалы

- [STM32 MONO LDR](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/Pangaea_CP100FX_1.ldr), Git blob `8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6`, 178884 bytes. Анализ относится именно к этому образу, не к double FIR или stereo LDR. Владелец подтвердил, что образ использовался на плате MONO.
- Схема владельца `PN_FX_V2B_Mod01-circuit.PDF`, PN_FX Rev. 2B / Analog Mod.01, 06.07.2016, 3 листа; SHA-256 `ce878cd8415771ff4d126bbc50ff39f90c9865988284d6b81ed116b7ad135b85`. Оригинал предоставлен в чате, не опубликован повторно в этом публичном репозитории. [Проверенная карта выводов](mono-hardware.md).
- [STM32 firmware dev](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/tree/dev): пресеты, дескрипторы параметров, setters, GUI, SPI transport; [существующее описание протокола](../sharc-dsp.md).
- [ADSP-214xx HRM](https://www.analog.com/media/en/dsp-documentation/processor-manuals/adsp-214xx_hwr_rev1.1.pdf), SHARC Programming Reference и Loader and Utilities Manual; [Ghidra SHARC ISA/VISA extension](https://github.com/roblg/ghidra-sharc).

- [Ultima U2 source, pinned d5828215](https://github.com/DIME-TILL-DEATH/ultima_u2_src/tree/d5828215fdbca7ad89335309e34c4568112802b3): сравнительный источник, предложен владельцем; 14 amp arrays and 18 ER/RV tables bit/word-exact matches, but variant-specific DSP differences. [Cross-reference](ultima-cross-reference.md).


## Карта документов

### Оригинальная прошивка и аппаратная часть

- [binary-analysis.md](binary-analysis.md)
- [firmware-map.md](firmware-map.md)
- [mono-hardware.md](mono-hardware.md)
- [audio-link-and-usb.md](audio-link-and-usb.md)
- [spi-and-interrupts.md](spi-and-interrupts.md)
- [command-dispatch.md](command-dispatch.md)
- [protocol-and-modules.md](protocol-and-modules.md)
- [parameter-case-map.md](parameter-case-map.md)
- [audio-dataflow.md](audio-dataflow.md)
- [legacy-audio-isr.md](legacy-audio-isr.md)
- [feedback-and-leds.md](feedback-and-leds.md)
- [led-reconstruction.md](led-reconstruction.md)

### DSP-алгоритмы, коэффициенты и параметры

- [amp-type-tables.md](amp-type-tables.md)
- [biquad-dynamics-reconstruction.md](biquad-dynamics-reconstruction.md)
- [dynamics-port-reconstruction.md](dynamics-port-reconstruction.md)
- [eq-port-reconstruction.md](eq-port-reconstruction.md)
- [preamp-port-reconstruction.md](preamp-port-reconstruction.md)
- [master-presence-reconstruction.md](master-presence-reconstruction.md)
- [chorus-reconstruction.md](chorus-reconstruction.md)
- [modulation-er-reconstruction.md](modulation-er-reconstruction.md)
- [modulation-port-reconstruction.md](modulation-port-reconstruction.md)
- [resonance-filter-reconstruction.md](resonance-filter-reconstruction.md)
- [tremolo-reconstruction.md](tremolo-reconstruction.md)
- [delay-reconstruction.md](delay-reconstruction.md)
- [delay-core-reconstruction.md](delay-core-reconstruction.md)
- [er-port-reconstruction.md](er-port-reconstruction.md)
- [reverb-reconstruction.md](reverb-reconstruction.md)
- [reverb-default-reconstruction.md](reverb-default-reconstruction.md)
- [time-runtime.md](time-runtime.md)
- [time-return.md](time-return.md)
- [fir-ir-reconstruction.md](fir-ir-reconstruction.md)
- [fir-exchange-reconstruction.md](fir-exchange-reconstruction.md)
- [remaining-controls.md](remaining-controls.md)
- [ultima-cross-reference.md](ultima-cross-reference.md)
- [legacy-bugs.md](legacy-bugs.md)

### Ресурсы, квалификация и решения

- [compute-budget.md](compute-budget.md)
- [full-slot-profile.md](full-slot-profile.md)
- [preset-memory.md](preset-memory.md)
- [source-completion.md](source-completion.md)
- [reconstruction-plan.md](reconstruction-plan.md)
- [library-decisions.md](library-decisions.md)

## Итог и ограничения

- Восстановлены 16 семейств DSP-обработок и выходная утилита; актуальная библиотека включает 17 самостоятельных модулей. Исследовательская квалификация: 23 C-теста и sanitizer-прогоны PASS (исторический результат, не текущий набор тестов).
- Порядок Audio ISR дополнен анализом CAB_CONFIG: 64 комбинации, 584 проверки. См. [legacy-audio-isr.md](legacy-audio-isr.md).
- Полная дизассемблировка всех ISR/IRQ/служебных веток, точное исходное округление и крайние состояния, аппаратная FIR-задержка, target timing и прослушивание не объявляются подтверждёнными.
- Различать BINARY, STM32, SCHEMATIC, RELATED SOURCE, OWNER, HYPOTHESIS и TESTED. Не переносить выводы о MONO на DEV_BOARD/STEREO без проверки. Не изменять действующий Audio ISR, NAM или SPI без отдельного согласования.

## Исторические результаты проверок

Ниже — зафиксированные на этапах исследования численные результаты и ограничения. Упоминания «Next», старых исходников и тестов описывают состояние на момент исследования, а не текущие задачи. Актуальный план — [ROADMAP.md](../../ROADMAP.md).

Latest milestone: stage 1 bounded closure (tuner 48k/4k, RX consumer deferred); stage 2 SPI32 polling and interrupt mask anchors mapped, exhaustive indirect IRQ proof deferred; stage 3 LED next. See plan and Handoff for status.

Stage 3 result: [LED reconstruction](led-reconstruction.md). Core logic mapped; nonblocking timing/polarity and exact edge conditions deferred. Next stage 4: map module parameter dispatch and coefficient conversion.

Stage 4 in progress: Tremolo coefficient equations and nested case table recovered, isolated header reference and host checks PASS; waveform math and full state/chain remain open. Delay nested table and TAP timing decoded; remaining Delay/global tempo and other module coefficients next.

Stage 4 milestone B: Delay laws + host test, 13 nested tables, global tempo handling, half-rate foreground DSP and early/late modulation slots. See new documents above. Next decode remaining per-module controls and complete CFG/audio dataflow.

Stage 4 milestone C: remaining module families analyzed; isolated algebraic subset host test PASS 4862 checks. See [remaining controls](remaining-controls.md) and [amp banks](amp-type-tables.md). Complex filter and state-dependent parameters remain explicitly open; no full module equivalence claimed.

Stage 4D: Ultima U2 cross-reference: 1792/1792 amp float words and 250/250 ER/RV declared integer words match; first-order filter and dynamics reference host PASS 18070 checks. Source-assisted, not original target equivalence. Prioritize shared helpers and matched DSP networks.

Stage4E: [Biquad/dynamics](biquad-dynamics-reconstruction.md), host reference 25640 checks PASS. Exact original arithmetic/chain not yet verified.

Stages5/6 milestone A: [FIR/IR](fir-ir-reconstruction.md), three accelerator channels 4096+4096+1024 taps, 24-frame staging, ordinary MONO cabinet sum and input routing, startup/runtime IR storage, 29 static original-data assertions PASS. Exact impulse alignment, timing and alternative modes not verified.

Stage7A: [FL/PH/ER](modulation-er-reconstruction.md), source-assisted modulation cores and original-instruction-compared ER network. Host PASS3935; ER restricted interpreter 236 instructions/10 synthetic states. No original target execution.

Stage7B: [Reverb modes and networks](reverb-reconstruction.md) (72/73 per-mode literal magnitudes match U2, Default separate), [Delay sample trace](delay-core-reconstruction.md) (fractional taps, three reverse fades, feedback filter routing, ring and tails). Static evidence checkpoint; full kernels and original comparison remain open.

Stage7C: [Delay core](delay-core-reconstruction.md) C reference with owner-approved HPF→LPF correction, diagnostic original overwrite, restricted original-window comparison 40 cases and host PASS34536 (also ASan/UBSan). Phase/tail wrapper pending.

Stage7D: [Reverb six-mode executable mathematical networks](reverb-reconstruction.md), restricted original instruction-window comparisons: 640 layouts/61440 word checks, 896 Spring Time checks, 66 sample states including full ring, 22 Plate tap probes. JS references and C fixtures saved; C port and Default type0/outer wrapper remain open.

Stage7E: [six Reverb C cores](reverb-reconstruction.md), host PASS11797275 normal and ASan/UBSan, original sequential windows 1024 ticks/mode, C aggregate/endpoint comparison, 18 long host impulse runs. Default and outer wrapper open.

Stage7F: [Default Reverb](reverb-default-reconstruction.md), both original feedback routes and short input delay, 12 original single states/2048 sequential ticks, C PASS2290616 normal+ASan/UBSan. All seven sample cores available; Default control initialization and common wrapper open.

Stage7G: [Reverb PreDelay and common advance](reverb-reconstruction.md), 48 original preamble cases/786432 ring words exact, 36 phase/cursor cases, C helpers PASS983336 normal+ASan/UBSan. Full enable/tails and Default control init pending.

Stage7H: [Delay/Reverb half-rate runtime and control completion](time-runtime.md). Default negative gain and exact line layout, Delay phase/hold and compensated D2, ordinary/override wet and Tails transitions, isolated combined C runtime. Reduced original-window checks and host PASS461249. Tail wire0=On; nonzero=Off. Original 48k return/send, final mix, full command adapter and target precision remain open.

Stage7I: [Delay/Reverb 48k return and wire adapters](time-return.md). Exact 64-word FIR table and held-sample return; cascaded HPF/LPF, dry law, sends and independent Delay wet branch in final mix. Connected ID7/ID8 reference ports, reduced window verification and host PASS4496. Full target scheduler/boot and raw mode/ramp producers remain open.

[Compute budget (CCLK/frame, A2 Full/Lite)](compute-budget.md) — обязательная оценка текущего C и оптимизированной цели для каждого модуля; baseline 400/450 MHz, real DEV_BOARD Fs, FIR/SDRAM/transition separate. Planning ranges, not new target measurements.

[Preset bank and accelerator plan](preset-memory.md): 100 slots can all store canonical A2 Full + 8192 float32 IR + 1 KiB parameters in external SDRAM (~8.04 MiB payload). Preserve long Cabinet on FIRA, evaluate IIRA for parametric EQ and tone cascades; actual external allocation, switching and accelerator benchmarks pending.


Stage7J: [ER port / shared time-effect routing](er-port-reconstruction.md). Connected ID17 Mix/Size, FIR-only stereo return, actual disabled-foreground gating, dry/mix and B78D8 ramp. Corrected ER and Reverb send: each input adds both Delay return slots, final sum remains channel-local. Original restricted windows 56 cases max abs error 0. Updated compute model, host test source extended (new host build not run here). No production/NAM/STM32 changes.

Stage7K: [Flanger/Phaser sample and wire ports](modulation-port-reconstruction.md), 6 HPF/phase states +8 FL +8 PH original restricted window states, max abs error 0; FL 2048-word ring, 16384 compared words across eight cases. ID13/ID6 positions0..7 isolated adapters, pre/post and enable explicit. C test source added, not compiled here. Compute ranges maintained. LED/ISR gating/preset init and target tests open. Next Chorus.

Stage7L: [Chorus normal modes](chorus-reconstruction.md). Four of six wire modes (internal1..4), exact restricted original sample comparisons 24 states / 49152 ring cells, 108 type-dependent control comparisons with normalization inputs explicit. C reference and test source added, new C build not run here. Detune/MidSide Dub remain open. Budget and SDRAM allowance updated. Later split header-only references into module-specific .c/.h without changing math, per owner.

Stage7M: [Chorus completion](chorus-reconstruction.md#stage7m--completion-of-detune-and-midside-dub), all six modes C reference. Detune four weighted interpolated taps and read-only sqrt window; MidSide fixed cascade and retained C0061 offset. 44 original sample states, 114688 ring/window cells, 108 controls, 2048 startup window values, zero error for compared states. C host source extended, not compiled here. Budget updated; no production/target changes. Next Tremolo/RF.

Stage7M host validation follow-up: GCC C99 -O2 -Wall -Wextra -Werror -ffp-contract=off, and -O1 -g ASan+UBSan, both executed PASS58454. Exact source header/test blobs 05d73f3fa1bf7590d5c91d369073b062c1781553 / df62198a42e21e2a4961a68ccf82b5fe725a1ac7. The container could not resolve raw.githubusercontent.com, so used matching local source copies and only the identical used helper definitions from existing dependencies, not full repository build. Added six LDR-derived fixtures, all ring cells, phase/ramp/cursor/held_mod; output and write tolerance1e-7. Corrected MidSide LPF a1 hex literal to 0x1.3cbbeep-1f (exact word3F1E5DF7) before test. No target validation or cycle measurement. Historical uncompiled statements above superseded for Chorus only.

Stage7N: [Tremolo complete sample reference](tremolo-reconstruction.md), all3 waveforms and all7 wire controls, ordinary ISR skips disabled phase, gains1, late after DL/ER/RV. 144 original states/1296 comparisons max0 (math helpers abstracted); GCC and ASan/UBSan PASS99498 exact local source copies. Sin and Saw math expensive in C; separate LUT optimization projection. Budget and memory updated. Next RF. Production unchanged.

Stage7O: [Resonance Filter](resonance-filter-reconstruction.md), executable C core LPF/HPF/BPF, LFO Tri/Rand variants, Dyn and Ext, all15 wire controls. 216 original states/3672 comparisons max5.96e-8, 69 random-refresh calls with supplied synthetic RNG words; exact legacy rand sequence unresolved (explicit callback). C host PASS1523 normal and ASan/UBSan, exact local header/test and used dependency helpers; no full repo/target build. Correct Lo freq minimum .001, original negative dry term and signed detector retained. Budget100–180/45–100 C/optimized per frame, RNG refresh extra. Next exact RNG then dynamics/amp/preamp/EQ/Cab integration. No production changes.

Owner Full profile: [selectable FX slots and budget](full-slot-profile.md); continue complete legacy reconstruction regardless of profile.

Stage7P: [Gate and Compressor](dynamics-port-reconstruction.md), full valid-wire adapters and existing sample kernels, 720 Gate states/2880 checks and210 CM states/420 checks max0 (CM log/exp abstracted), C host+sanitizers PASS1808 exact new local source copies + used identical helper definitions. Gate detector advances during ordinary bypass, reopening can leave negative gain (preserve, flag for production decision). CM pos4 Release, bypass freezes envelope. Estimates unchanged18–40/8–18 and190–560/75–195 C/optimized. Next RF RNG and EQ/Preamp/PA/Cab, no production changes.

Stage7Q: [DF-II cascade and parametric EQ](eq-port-reconstruction.md), exact original state/packing loop 72 states/648 checks and ordinary post-cut route32/416, max0. ID9 gain/cuts/placement and ID22 signed controls, pre/post only moves 5 bands; cuts remain post, post history advances even bypassed. C host test source not yet compiled. Presence/Master/Preamp share DF-II helper, remaining routing/nonlinear/controls to close. [Potential defects](legacy-bugs.md), owner prioritizes algorithm recovery over detailed budget. No production changes.

Stage7R: [Preamp nonlinear and Amp bank selection](preamp-port-reconstruction.md): six DF-II sections in memory order, input Gain, asymmetric clipping (positive .21697 / negative -.7117 threshold), output Volume and monitor; 84 original states/168 comparisons max0 (division abstracted), ID26 adapter. All23 ID23 bank cases checked including 2048 scaled words (types2/3 all1.5) and Flat no-copy; 23552 word comparisons exact. C test source not compiled. PA/cab full route, Master/Presence, exact RNG remain open. Rough Preamp135–300/55–120 cycles, no detailed budget recalculation.

Stage7S: [Cabinet/PA ordinary route and FIR software exchange](fir-exchange-reconstruction.md). ID11/3 adapters, PA enabled Master→clip→Level→compensation, Flat selects current stage vs delayed FIR; cabinet enabled updates input then dry/wet selects, disabled holds latch. Original exchange8 states/74680 comparisons, route96/288, PCM27, all zero error (accelerator outputs supplied, divide abstracted). C source/test not compiled. Separate chronological IR8192 oracle NOT proven original alignment. FIRA target and alternate routes remain open; no production changes or detailed budget recalculation.

Stage7T: [Master EQ and Presence](master-presence-reconstruction.md), separate 3+1 DF-II stages, ID9 pos7–11, mid high/low byte transaction; 404 original argument states/1616 checks max0 (coefficient helpers abstracted). Shelf/peak mathematical coefficients source-assisted, alternate placement/fades unresolved; new C test not compiled. Rough 60–120/25–55 Master, 20–40/8–20 Presence cycles. No production changes.

Stage7U: RF integer RNG recovered: seed low32=seed-1, high32=0, 64-bit LCG, masked high-word return, reseed per RF refresh. 360 transitions/189 seed windows/1458 checks max0, opcode-checked local overrides, stack/ABI excluded. Original-provider wrapper added, injected callback retained. C fixture test not compiled. [Evidence](resonance-filter-reconstruction.md). No production changes.

Stage8A: [modular source completion](source-completion.md). 21 former reference headers -> 20 module/utility .c/.h pairs plus generated PA bank asset, 222 existing function bodies and 3 tables preserved, all16 effect/filter stages plus output utility. Added exact22528-word PA bank source and reproducible pinned-LDR generator, LFO startup factory (libm substitute), 23-program isolated host Makefile. All three CCES source entries exclude legacy_modules; production/NAM/STM32 unchanged. Remaining FIRA alignment, full ISR/preset routing, original math precision and target qualification explicitly open. Historical header-only and old research Makefile commands are not runnable in dev. No detailed budget recalculation.

Stage8A host PASS: [GitHub Actions run 51938973193](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/actions/runs/51938973193) on `93b4761`, all21 translation units, all23 C99 test programs and all23 ASan+UBSan test programs successful. First run's transitive string.h dependency fixed in test sources only. No target execution. [Source completion and qualification](source-completion.md).

