# План восстановления legacy MONO firmware

2026-12-25. Scope: LDR blob 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6. Восстановление исходного поведения отдельно от развития новой прошивки. Источники и критерии: [README](README.md). Рабочие названия функций не являются исходными символами.

| Этап | Задача | Критерий завершения | Статус |
|---|---|---|---|
| 1 | SPORT, PCG, DMA, двусторонний I2S, USB Audio feasibility | SRU mapping, clocks, descriptors, buffer consumers, runtime clock changes; feasibility and limitations | Закрыт в согласованном scope: 48k/4k tuner switch recovered; indirect RX consumer deferred. [Evidence](audio-link-and-usb.md) |
| 2 | SPI, IRQ и foreground | Decode registration/PICR/IMASK/MODE1, exact SPICTL/STAT; separate direct polling from IRQ-latched hardware state and software flag; READY/overrun/MISO | Основной результат получен: SPI32 polling, separate B78F1 flag, boot/runtime mask evidence; exhaustive indirect/PICR proof deferred. [Evidence](spi-and-interrupts.md) |
| 3 | LED, Timer1, индикация | Menu source selector to DSP state, TAP/LFO rate, PWM timing, attack/hold/decay, net polarity and tuner transitions | Основной результат получен: 4 LFO phase anchors, quadratic PWM, TAP count, peak LEDs; exact edge cases deferred. [Evidence](led-reconstruction.md) |
| 4 | Command dispatch | Complete command table and argument widths, boot protocol, IR/preset transfer, globals and bounds | В процессе: 33 module entries, 13 nested tables / 134 entries, Tremolo/Delay plus all remaining module families parameter pass, selected laws and host references, global tempo anchors; U2 cross-reference recovered first-order filter and compressor controls, peaking and six-section Preamp tone args, compressor state/makeup, static clip recovered; complex remaining effect states open. [Tremolo](tremolo-reconstruction.md), [Map](command-dispatch.md) |
| 5 | Audio ISR | Full VISA CFG incl delay slots, DMA cadence, sample conversions, buffers, monitor channels, bypass/mute | TCB/entry anchors; half-rate foreground Delay/ER/Reverb, parity flag, shared buffers, ISR mix mapped. [Dataflow](audio-dataflow.md) |
| 6 | Module order | Real dataflow incl EQ/PH/FL pre/post, Tremolo vs Delay/ER/Reverb, IR, dry/wet/tails | Ordinary-route Tremolo late/post wet mix strong evidence; PH/FL dual slots, EQ selector; exact IR and alternate paths open. [Dataflow](audio-dataflow.md) |
| 7 | Module reconstruction | Parameter conversion, coefficient math, state/layout, precision; isolated source in legacy_modules | Partial Tremolo/Delay/controls, first-order filter/Gate, biquad/tone, compressor sample and static clip references; full effect state open |
| 8 | Verification | Reference vectors, numerical and behavioral comparisons, target tests when owner has hardware/CCES | Host algebraic/state tests PASS (latest 25640 checks); actual U2-vs-LDR data match 1792+250 words; no original-LDR execution or target comparison |

Across all stages: preserve LDR addresses, instruction parcels, register references, source blob and confidence. Build a full control-flow-aware ISA/VISA disassembly (including indirect branches, data islands and delay slots), cross-check critical code against manuals and STM32 callers. Do not equate scanned patterns with exhaustively decoded functions. Keep reconstructed code isolated from production, and do not conflate potential new features (USB Audio) with legacy functionality. Make one meaningful commit per milestone.

Current next actions: [Ultima cross-reference](ultima-cross-reference.md) is a major acceleration path. Verify peaking/shelf coefficient helpers and six-section Preamp against matching source; reconstruct nonlinear amp/output limiter, Gate/Compressor consumer, FL/PH state. Then ER tap network, RV mode-specific graphs using exact tables, Delay ring/tails and CP-only Chorus/Tremolo/RF; finish ISR CFG, exact IR/accelerator scheduling. Do not transplant U2 timing/Q/mix/gain or chain. No changes to STM32/production required for this investigation.

## Scope decision 2026-12-25

Owner requested one additional bounded pass on secondary stage-1 questions and then move on. Tuner clock resolved; RX indirect consumer deferred. SPI runtime architecture now sufficiently mapped to proceed to LED stage, without claiming exhaustive PICR/indirect IRQ proof. Stage-4 dispatch table recovered as a useful byproduct. Next trace B7B03 selector and PWM width/signal state, then map parameter setters and sample processing. No production changes.

Stage 3 completed for present scope: [LED algorithms](led-reconstruction.md). Do not mistake peak detector floor 0.0005 for an envelope decay coefficient; actual effect smoothing remains separate. Next stage 4.

Stage 4 milestone A: [Tremolo control](tremolo-reconstruction.md) and [Delay case/TAP map](command-dispatch.md). Next focus Delay/global tempo coefficients, other module nested tables and setters, then full audio dataflow. No complete Tremolo claimed; exact legacy math, waveform lookup/shape and enable/smoothing state transitions remain.

Stage 4 milestone B: [Delay](delay-reconstruction.md), [nested cases](parameter-case-map.md), [dataflow](audio-dataflow.md). Core laws and half-rate schedule mapped; complete DSP algorithms, filter coefficient helpers, ring interpolation, reverse/tails and original equivalence open. Continue stage4 rather than claiming completion.

Stage 4 milestone C: [all remaining module families parameter pass](remaining-controls.md), [Amp banks](amp-type-tables.md). New header reference and actual host PASS 4862 checks. Complete filter helpers, dynamics and mode-dependent Reverb/Chorus state remain open; stage4 not marked fully complete. Use explicit U/B status rather than inventing missing formulas.

Stage4D: exact U2 matches and source-assisted filter/dynamics reference, 18070 host checks PASS. ER count corrected, Compressor KNEE position confirmed Release coefficient, preamp tone laws and amp clip strong candidate. Stage4 not fully closed; original CFG/precision remains open.

Stage4E: [Biquad/dynamics](biquad-dynamics-reconstruction.md). Coefficient helper and compressor state progress; continue IR/FIR and pre/post routing, then modulation/time effects. Host math tests only, not full stage closure.
