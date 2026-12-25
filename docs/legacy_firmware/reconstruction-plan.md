# План восстановления legacy MONO firmware

2026-12-25. Scope: LDR blob 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6. Восстановление исходного поведения отдельно от развития новой прошивки. Источники и критерии: [README](README.md). Рабочие названия функций не являются исходными символами.

| Этап | Задача | Критерий завершения | Статус |
|---|---|---|---|
| 1 | SPORT, PCG, DMA, двусторонний I2S, USB Audio feasibility | SRU mapping, clocks, descriptors, buffer consumers, runtime clock changes; feasibility and limitations | Частично: init/TCB recovered, RX consumer and runtime changes open. [Evidence](audio-link-and-usb.md) |
| 2 | SPI, IRQ и foreground | Decode registration/PICR/IMASK/MODE1, exact SPICTL/STAT; separate direct polling from IRQ-latched hardware state and software flag; READY/overrun/MISO | Direct polling established; exhaust IRQ paths |
| 3 | LED, Timer1, индикация | Menu source selector to DSP state, TAP/LFO rate, PWM timing, attack/hold/decay, net polarity and tuner transitions | MCU selector found, pulse edges identified; full mapping/math open |
| 4 | Command dispatch | Complete command table and argument widths, boot protocol, IR/preset transfer, globals and bounds | Open |
| 5 | Audio ISR | Full VISA CFG incl delay slots, DMA cadence, sample conversions, buffers, monitor channels, bypass/mute | TCB/entry anchors recovered |
| 6 | Module order | Real dataflow incl EQ/PH/FL pre/post, Tremolo vs Delay/ER/Reverb, IR, dry/wet/tails | Open; GUI alone insufficient |
| 7 | Module reconstruction | Parameter conversion, coefficient math, state/layout, precision; isolated source in legacy_modules | Open |
| 8 | Verification | Reference vectors, numerical and behavioral comparisons, target tests when owner has hardware/CCES | Open |

Across all stages: preserve LDR addresses, instruction parcels, register references, source blob and confidence. Build a full control-flow-aware ISA/VISA disassembly (including indirect branches, data islands and delay slots), cross-check critical code against manuals and STM32 callers. Do not equate scanned patterns with exhaustively decoded functions. Keep reconstructed code isolated from production, and do not conflate potential new features (USB Audio) with legacy functionality. Make one meaningful commit per milestone.

Current next actions: finish stage 1 by tracing indirect references/aliases to DM E4BD0 and descriptor E49B0, verify whether DSP consumes STM32 TX; trace PCG_CTL_A1 writes at 126B6E/126B7B and tuner Fs discrepancy. Then stage 2: prove runtime mask/PICR and all SPI IRQ registration paths. Stage 3: follow module 15 selector, module 14 tuner enable, module 32 tempo, delay parameter handling and timer width writes. No changes to STM32/production required for this investigation.
