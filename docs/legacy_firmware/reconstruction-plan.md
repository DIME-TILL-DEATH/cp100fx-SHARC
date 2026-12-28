# План восстановления legacy MONO firmware

> Historical research plan; closed for sonic reconstruction, not an open task list. Old source paths, scripts and tests describe the original investigation only and are not retained in dev. See [ROADMAP.md](../../ROADMAP.md) and [library-decisions.md](library-decisions.md) for current work.

## Итог этапа 2026-12-26

По решению владельца цель — восстановить характер звучания, а не побитовую идентичность. Все 16 семейств обработок восстановлены и проверены на host; 23 C-теста и sanitizer-прогоны PASS в исследовательском снимке `a3fd07b`. Порядок Audio ISR дополнен анализом CAB_CONFIG: 64 комбинации, 584 проверки. Исследование закрыто в необходимом для переноса DSP объёме. Остаточные вопросы полной дизассемблировки ISR/IRQ/служебных веток, аппаратной FIR-задержки и исходных пограничных состояний не объявляются восстановленными. Актуальная библиотека находится в [effect-library](../../sharc-cces/effect-library/README.md) в dev. Описание оригинального [Audio ISR](legacy-audio-isr.md) сохранено здесь. Прежняя попытка интеграции отвергнута, исследовательский код и тесты не сохраняются; интеграция с framework отложена до явного решения владельца. Target qualification, listening, SDRAM/accelerators and preset/control migration remain open.

## Исторический план и журнал

**Current source layout:** [modular C library and host build](source-completion.md). Historical stage notes below refer to their respective snapshots.

2026-12-25. Scope: LDR blob 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6. Восстановление исходного поведения отдельно от развития новой прошивки. Источники и критерии: [README](README.md). Рабочие названия функций не являются исходными символами.

| Этап | Задача | Критерий завершения | Статус |
|---|---|---|---|
| 1 | SPORT, PCG, DMA, двусторонний I2S, USB Audio feasibility | SRU mapping, clocks, descriptors, buffer consumers, runtime clock changes; feasibility and limitations | Закрыт в согласованном scope: 48k/4k tuner switch recovered; indirect RX consumer deferred. [Evidence](audio-link-and-usb.md) |
| 2 | SPI, IRQ и foreground | Decode registration/PICR/IMASK/MODE1, exact SPICTL/STAT; separate direct polling from IRQ-latched hardware state and software flag; READY/overrun/MISO | Основной результат получен: SPI32 polling, separate B78F1 flag, boot/runtime mask evidence; exhaustive indirect/PICR proof deferred. [Evidence](spi-and-interrupts.md) |
| 3 | LED, Timer1, индикация | Menu source selector to DSP state, TAP/LFO rate, PWM timing, attack/hold/decay, net polarity and tuner transitions | Основной результат получен: 4 LFO phase anchors, quadratic PWM, TAP count, peak LEDs; exact edge cases deferred. [Evidence](led-reconstruction.md) |
| 4 | Command dispatch | Legacy effect parameter decoding | Основные параметры всех эффектов восстановлены; полная служебная таблица/границы не являются целью переноса. |
| 5 | Audio ISR | Sound-relevant dataflow | Закрыт в согласованном объёме: обычный и CAB_CONFIG-маршруты, 48/24 kHz, FIR paths, mix; target timing and complete CFG deferred. |
| 6 | Module order | Real dataflow | Восстановлены обычный и альтернативные маршруты PA/CAB/Presence; EQ/PH/FL pre/post, Tremolo post wet mix. |
| 7 | Module reconstruction | Sound algorithm C references | Все 16 семейств; modular C source and tests complete in reference snapshot. |
| 8 | Verification | Host and target | 23 host tests + sanitizer PASS; 64 route combinations / 584 checks. Target/audio comparison remains open. |

Across all stages: preserve LDR addresses, instruction parcels, register references, source blob and confidence. Build a full control-flow-aware ISA/VISA disassembly (including indirect branches, data islands and delay slots), cross-check critical code against manuals and STM32 callers. Do not equate scanned patterns with exhaustively decoded functions. Keep reconstructed code isolated from production, and do not conflate potential new features (USB Audio) with legacy functionality. Make one meaningful commit per milestone.

Current next actions: [Ultima cross-reference](ultima-cross-reference.md) and [FIR/IR](fir-ir-reconstruction.md) establish coefficient references and ordinary FIR routing. Continue FL/PH state, ER tap network, RV mode-specific graphs using exact tables, Delay ring/tails and CP-only Chorus/Tremolo/RF. Finish ISR CFG incl master/Presence, alternate cabinet modes and exact FIR latency/impulse alignment. Do not transplant U2 timing/Q/mix/gain or chain. No changes to STM32/production required for this investigation.

## Scope decision 2026-12-25

Owner requested one additional bounded pass on secondary stage-1 questions and then move on. Tuner clock resolved; RX indirect consumer deferred. SPI runtime architecture now sufficiently mapped to proceed to LED stage, without claiming exhaustive PICR/indirect IRQ proof. Stage-4 dispatch table recovered as a useful byproduct. Next trace B7B03 selector and PWM width/signal state, then map parameter setters and sample processing. No production changes.

Stage 3 completed for present scope: [LED algorithms](led-reconstruction.md). Do not mistake peak detector floor 0.0005 for an envelope decay coefficient; actual effect smoothing remains separate. Next stage 4.

Stage 4 milestone A: [Tremolo control](tremolo-reconstruction.md) and [Delay case/TAP map](command-dispatch.md). Next focus Delay/global tempo coefficients, other module nested tables and setters, then full audio dataflow. No complete Tremolo claimed; exact legacy math, waveform lookup/shape and enable/smoothing state transitions remain.

Stage 4 milestone B: [Delay](delay-reconstruction.md), [nested cases](parameter-case-map.md), [dataflow](audio-dataflow.md). Core laws and half-rate schedule mapped; complete DSP algorithms, filter coefficient helpers, ring interpolation, reverse/tails and original equivalence open. Continue stage4 rather than claiming completion.

Stage 4 milestone C: [all remaining module families parameter pass](remaining-controls.md), [Amp banks](amp-type-tables.md). New header reference and actual host PASS 4862 checks. Complete filter helpers, dynamics and mode-dependent Reverb/Chorus state remain open; stage4 not marked fully complete. Use explicit U/B status rather than inventing missing formulas.

Stage4D: exact U2 matches and source-assisted filter/dynamics reference, 18070 host checks PASS. ER count corrected, Compressor KNEE position confirmed Release coefficient, preamp tone laws and amp clip strong candidate. Stage4 not fully closed; original CFG/precision remains open.

Stage4E: [Biquad/dynamics](biquad-dynamics-reconstruction.md). Coefficient helper and compressor state progress; continue IR/FIR and pre/post routing, then modulation/time effects. Host math tests only, not full stage closure.

Stages5/6 milestone A: [FIR/IR reconstruction](fir-ir-reconstruction.md). Primary/auxiliary long mono IR, independent amp FIR, original 24-frame accelerator batch and sample staging, startup/runtime storage and ordinary pre/post positions. 29 static assertions on original words/geometry. No original timing or impulse response execution; full stages remain open.

Stage7A: [FL/PH/ER](modulation-er-reconstruction.md). FL/PH sample cores, ER core compared to interpreted original parcels. Continue Reverb and Delay. Exact target precision/cadence and modulation table generation open.

Stage7B checkpoint (owner requested bounded work before context exhaustion): Reverb seven-mode dispatch, ring layout, source-assisted network shapes and 72/73 literal comparison; Delay sample path, three reverse fades, independent HPF/LPF feedback writes and cursor/tail anchors documented. See [Reverb](reverb-reconstruction.md), [Delay core](delay-core-reconstruction.md). Neither full C kernel nor original execution complete. Next implement and verify Delay core/state, then each Reverb network with special Default/Spring attention. Continue FL/PH original comparison and ER long sequences later. No changes to production, NAM or other repositories.

Stage7C: [Delay sample core](delay-core-reconstruction.md) implemented and compared to restricted original-window interpreter (40 cases; helper modulo abstracted). Owner-approved feedback HPF→LPF correction in normal C entry; diagnostic legacy mode only. Host PASS34536 normal and ASan/UBSan. Complete phase/hold/tail integration still open; continue Reverb networks.

Stage7D: [Reverb](reverb-reconstruction.md) six modes 1..6 pass restricted original-window comparison (66 states, max output2.331e-7, full-ring4.769e-7); 640 layout runs/61440 exact comparisons, 896 Spring coefficients, 22 Plate probes. Preserve Plate A10/B11 active taps; Spring folded coefficient resolved. JS network model, limited interpreter and C regression fixtures saved. Next C port, long sequences, separate Default type0 and wrapper/control state. Context checkpoint; production/NAM/STM32 unchanged.

Stage7E: [Reverb C types1..6](reverb-reconstruction.md), exact pinned fixture full-ring comparison, original sequential 6144 ticks aggregate/endpoint checks, layout hashes, 18 host long impulses; PASS11797275 both normal and sanitizer. Default/outer wrapper remain next. No production integration.

Stage7F: [Default](reverb-default-reconstruction.md) sample core both routes verified and implemented in C, explicit lengths/gains; 12 single states plus 2048 sequential original ticks, host PASS2290616. Next original Default coefficient initialization, outer Reverb wrapper and Delay wrapper, then Chorus/Tremolo/RF and full chain. No production integration.

Stage7G: verified and implemented Reverb shared PreDelay (write doubled input before read; 129*v, 16384 ring) and types1..6 post-core phase/cursor. 48+36 restricted original cases; C PASS983336. Next Default coefficient initialization and full wet/tails/mode-change wrapper, Delay wrapper, Chorus/Tremolo/RF. All seven C cores exist, not complete effects. No production changes.

Stage7H: [Delay/Reverb half-rate runtime and control completion](time-runtime.md). Default negative gain and exact line layout, Delay phase/hold and compensated D2, ordinary/override wet and Tails transitions, isolated combined C runtime. Reduced original-window checks and host PASS461249. Tail wire0=On; nonzero=Off. Original 48k return/send, final mix, full command adapter and target precision remain open.

Stage7I: [Delay/Reverb 48k return and wire adapters](time-return.md). Exact 64-word FIR table and held-sample return; cascaded HPF/LPF, dry law, sends and independent Delay wet branch in final mix. Connected ID7/ID8 reference ports, reduced window verification and host PASS4496. Full target scheduler/boot and raw mode/ramp producers remain open.

Stage7I compute-budget extension (owner request): [compute budget](compute-budget.md) and reproducible estimate script. Each module milestone must update C-reference and optimized target cycles/frame, 48k load, channel/rate and placement assumptions; distinguish M/E/P; account for full-rate return, FIR accelerator, external stalls and transient/clear costs. Evaluate combined A2 Full/Lite; no new target performance result. Next ER/FL/PH and other modules with this budget maintained.

Owner decision: [preset bank and accelerator plan](preset-memory.md). Support up to100 Full+8192 IR records in SDRAM, active hot states SRAM; no per-slot model histories. Retain Cabinet8192 FIRA, prioritize IIRA evaluation for parametric EQ/Preamp/Master/Presence with B32 SIMD comparison and concurrent NAM/FIRA validation. Separate storage capacity from switch latency and target deadline. Design/qualification only, not current implementation.


Stage7J: [ER port / shared time-effect routing](er-port-reconstruction.md). Connected ID17 Mix/Size, FIR-only stereo return, actual disabled-foreground gating, dry/mix and B78D8 ramp. Corrected ER and Reverb send: each input adds both Delay return slots, final sum remains channel-local. Original restricted windows 56 cases max abs error 0. Updated compute model, host test source extended (new host build not run here). No production/NAM/STM32 changes.

Stage7K: [Flanger/Phaser sample and wire ports](modulation-port-reconstruction.md), 6 HPF/phase states +8 FL +8 PH original restricted window states, max abs error 0; FL 2048-word ring, 16384 compared words across eight cases. ID13/ID6 positions0..7 isolated adapters, pre/post and enable explicit. C test source added, not compiled here. Compute ranges maintained. LED/ISR gating/preset init and target tests open. Next Chorus.

Stage7L: [Chorus normal modes](chorus-reconstruction.md). Four of six wire modes (internal1..4), exact restricted original sample comparisons 24 states / 49152 ring cells, 108 type-dependent control comparisons with normalization inputs explicit. C reference and test source added, new C build not run here. Detune/MidSide Dub remain open. Budget and SDRAM allowance updated. Later split header-only references into module-specific .c/.h without changing math, per owner.

Stage7M: [Chorus completion](chorus-reconstruction.md#stage7m--completion-of-detune-and-midside-dub), all six modes C reference. Detune four weighted interpolated taps and read-only sqrt window; MidSide fixed cascade and retained C0061 offset. 44 original sample states, 114688 ring/window cells, 108 controls, 2048 startup window values, zero error for compared states. C host source extended, not compiled here. Budget updated; no production/target changes. Next Tremolo/RF.

Stage7M host validation follow-up: GCC C99 -O2 -Wall -Wextra -Werror -ffp-contract=off, and -O1 -g ASan+UBSan, both executed PASS58454. Exact source header/test blobs 05d73f3fa1bf7590d5c91d369073b062c1781553 / df62198a42e21e2a4961a68ccf82b5fe725a1ac7. The container could not resolve raw.githubusercontent.com, so used matching local source copies and only the identical used helper definitions from existing dependencies, not full repository build. Added six LDR-derived fixtures, all ring cells, phase/ramp/cursor/held_mod; output and write tolerance1e-7. Corrected MidSide LPF a1 hex literal to 0x1.3cbbeep-1f (exact word3F1E5DF7) before test. No target validation or cycle measurement. Historical uncompiled statements above superseded for Chorus only.

Stage7N: [Tremolo complete sample reference](tremolo-reconstruction.md), all3 waveforms and all7 wire controls, ordinary ISR skips disabled phase, gains1, late after DL/ER/RV. 144 original states/1296 comparisons max0 (math helpers abstracted); GCC and ASan/UBSan PASS99498 exact local source copies. Sin and Saw math expensive in C; separate LUT optimization projection. Budget and memory updated. Next RF. Production unchanged.

Stage7O: [Resonance Filter](resonance-filter-reconstruction.md), executable C core LPF/HPF/BPF, LFO Tri/Rand variants, Dyn and Ext, all15 wire controls. 216 original states/3672 comparisons max5.96e-8, 69 random-refresh calls with supplied synthetic RNG words; exact legacy rand sequence unresolved (explicit callback). C host PASS1523 normal and ASan/UBSan, exact local header/test and used dependency helpers; no full repo/target build. Correct Lo freq minimum .001, original negative dry term and signed detector retained. Budget100–180/45–100 C/optimized per frame, RNG refresh extra. Next exact RNG then dynamics/amp/preamp/EQ/Cab integration. No production changes.

Owner Full profile: [fixed Gate/NAM/IR + PRE/POST and spatial slot](full-slot-profile.md). Scope is future integration, not reduction in reconstruction coverage.

Stage7P: [Gate and Compressor](dynamics-port-reconstruction.md), full valid-wire adapters and existing sample kernels, 720 Gate states/2880 checks and210 CM states/420 checks max0 (CM log/exp abstracted), C host+sanitizers PASS1808 exact new local source copies + used identical helper definitions. Gate detector advances during ordinary bypass, reopening can leave negative gain (preserve, flag for production decision). CM pos4 Release, bypass freezes envelope. Estimates unchanged18–40/8–18 and190–560/75–195 C/optimized. Next RF RNG and EQ/Preamp/PA/Cab, no production changes.

Stage7Q: [DF-II cascade and parametric EQ](eq-port-reconstruction.md), exact original state/packing loop 72 states/648 checks and ordinary post-cut route32/416, max0. ID9 gain/cuts/placement and ID22 signed controls, pre/post only moves 5 bands; cuts remain post, post history advances even bypassed. C host test source not yet compiled. Presence/Master/Preamp share DF-II helper, remaining routing/nonlinear/controls to close. [Potential defects](legacy-bugs.md), owner prioritizes algorithm recovery over detailed budget. No production changes.

Stage7R: [Preamp nonlinear and Amp bank selection](preamp-port-reconstruction.md): six DF-II sections in memory order, input Gain, asymmetric clipping (positive .21697 / negative -.7117 threshold), output Volume and monitor; 84 original states/168 comparisons max0 (division abstracted), ID26 adapter. All23 ID23 bank cases checked including 2048 scaled words (types2/3 all1.5) and Flat no-copy; 23552 word comparisons exact. C test source not compiled. PA/cab full route, Master/Presence, exact RNG remain open. Rough Preamp135–300/55–120 cycles, no detailed budget recalculation.

Stage7S: [Cabinet/PA ordinary route and FIR software exchange](fir-exchange-reconstruction.md). ID11/3 adapters, PA enabled Master→clip→Level→compensation, Flat selects current stage vs delayed FIR; cabinet enabled updates input then dry/wet selects, disabled holds latch. Original exchange8 states/74680 comparisons, route96/288, PCM27, all zero error (accelerator outputs supplied, divide abstracted). C source/test not compiled. Separate chronological IR8192 oracle NOT proven original alignment. FIRA target and alternate routes remain open; no production changes or detailed budget recalculation.

Stage7T: [Master EQ and Presence](master-presence-reconstruction.md), separate 3+1 DF-II stages, ID9 pos7–11, mid high/low byte transaction; 404 original argument states/1616 checks max0 (coefficient helpers abstracted). Shelf/peak mathematical coefficients source-assisted, alternate placement/fades unresolved; new C test not compiled. Rough 60–120/25–55 Master, 20–40/8–20 Presence cycles. No production changes.

Stage7U: RF integer RNG recovered: seed low32=seed-1, high32=0, 64-bit LCG, masked high-word return, reseed per RF refresh. 360 transitions/189 seed windows/1458 checks max0, opcode-checked local overrides, stack/ABI excluded. Original-provider wrapper added, injected callback retained. C fixture test not compiled. [Evidence](resonance-filter-reconstruction.md). No production changes.

Stage8A: [modular source completion](source-completion.md). 21 former reference headers -> 20 module/utility .c/.h pairs plus generated PA bank asset, 222 existing function bodies and 3 tables preserved, all16 effect/filter stages plus output utility. Added exact22528-word PA bank source and reproducible pinned-LDR generator, LFO startup factory (libm substitute), 23-program isolated host Makefile. All three CCES source entries exclude legacy_modules; production/NAM/STM32 unchanged. Remaining FIRA alignment, full ISR/preset routing, original math precision and target qualification explicitly open. Historical research build commands are not runnable in dev; use the current effect-library Makefile for maintained code. No detailed budget recalculation.

Stage8A host PASS: [GitHub Actions run 51938973193](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/actions/runs/51938973193) on `93b4761`, all21 translation units, all23 C99 test programs and all23 ASan+UBSan test programs successful. First run's transitive string.h dependency fixed in test sources only. No target execution. [Source completion and qualification](source-completion.md).
