# План восстановления legacy MONO firmware

2026-12-25. Scope: LDR blob 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6. Восстановление исходного поведения отдельно от развития новой прошивки. Источники и критерии: [README](README.md). Рабочие названия функций не являются исходными символами.

| Этап | Задача | Критерий завершения | Статус |
|---|---|---|---|
| 1 | SPORT, PCG, DMA, двусторонний I2S, USB Audio feasibility | SRU mapping, clocks, descriptors, buffer consumers, runtime clock changes; feasibility and limitations | Закрыт в согласованном scope: 48k/4k tuner switch recovered; indirect RX consumer deferred. [Evidence](audio-link-and-usb.md) |
| 2 | SPI, IRQ и foreground | Decode registration/PICR/IMASK/MODE1, exact SPICTL/STAT; separate direct polling from IRQ-latched hardware state and software flag; READY/overrun/MISO | Основной результат получен: SPI32 polling, separate B78F1 flag, boot/runtime mask evidence; exhaustive indirect/PICR proof deferred. [Evidence](spi-and-interrupts.md) |
| 3 | LED, Timer1, индикация | Menu source selector to DSP state, TAP/LFO rate, PWM timing, attack/hold/decay, net polarity and tuner transitions | Основной результат получен: 4 LFO phase anchors, quadratic PWM, TAP count, peak LEDs; exact edge cases deferred. [Evidence](led-reconstruction.md) |
| 4 | Command dispatch | Complete command table and argument widths, boot protocol, IR/preset transfer, globals and bounds | В процессе: 33 module entries, 13 nested tables / 134 entries, Tremolo/Delay plus all remaining module families parameter pass, selected laws and host references, global tempo and IR storage/transfer anchors; U2 cross-reference recovered first-order filter and compressor controls, peaking and six-section Preamp tone args, compressor state/makeup, static clip recovered; complex remaining effect states open. [Tremolo](tremolo-reconstruction.md), [Map](command-dispatch.md) |
| 5 | Audio ISR | Full VISA CFG incl delay slots, DMA cadence, sample conversions, buffers, monitor channels, bypass/mute | SPORT TCB/entry anchors; half-rate foreground Delay/ER/Reverb, parity flag, shared buffers, ISR mix mapped; FIR three channels 24-frame batch/staging decoded. [FIR](fir-ir-reconstruction.md) [Dataflow](audio-dataflow.md) |
| 6 | Module order | Real dataflow incl EQ/PH/FL pre/post, Tremolo vs Delay/ER/Reverb, IR, dry/wet/tails | Ordinary-route Tremolo late/post wet mix strong evidence; PH/FL dual slots and EQ selector straddle Amp/Cab FIR; exact EQ/master substage and alternate paths open. [Dataflow](audio-dataflow.md) |
| 7 | Module reconstruction | Parameter conversion, coefficient math, state/layout, precision; isolated source in legacy_modules | Partial Tremolo/Delay/controls, first-order filter/Gate, biquad/tone, compressor sample and static clip references; full effect state open |
| 8 | Verification | Reference vectors, numerical and behavioral comparisons, target tests when owner has hardware/CCES | Host algebraic/state tests PASS (latest 25640 checks); actual U2-vs-LDR data match 1792+250 words; 29 static FIR/preset assertions PASS; no original-LDR execution or target comparison |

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

Stage7K: [Flanger/Phaser sample and wire ports](modulation-port-reconstruction.md), 6 HPF/phase states +8 FL +8 PH original restricted window states, max abs error 0; FL full ring 16384 cells. ID13/ID6 positions0..7 isolated adapters, pre/post and enable explicit. C test source added, not compiled here. Compute ranges maintained. LED/ISR gating/preset init and target tests open. Next Chorus.

Stage7L: [Chorus normal modes](chorus-reconstruction.md). Four of six wire modes (internal1..4), exact restricted original sample comparisons 24 states / 49152 ring cells, 108 type-dependent control comparisons with normalization inputs explicit. C reference and test source added, new C build not run here. Detune/MidSide Dub remain open. Budget and SDRAM allowance updated. Later split header-only references into module-specific .c/.h without changing math, per owner.

Stage7M: [Chorus completion](chorus-reconstruction.md#stage7m--completion-of-detune-and-midside-dub), all six modes C reference. Detune four weighted interpolated taps and read-only sqrt window; MidSide fixed cascade and retained C0061 offset. 44 original sample states, 114688 ring/window cells, 108 controls, 2048 startup window values, zero error for compared states. C host source extended, not compiled here. Budget updated; no production/target changes. Next Tremolo/RF.
