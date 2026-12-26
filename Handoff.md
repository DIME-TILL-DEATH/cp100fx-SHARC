# HANDOFF — CP100FX SHARC

## Текущая цель ветки legacy-firmware-analysis

Восстановить насколько возможно исходный код **оригинальных модулей обработки MONO** по STM32 LDR `Pangaea_CP100FX_1.ldr` (blob 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6), а не реализовать новые эффекты. Отдельная исследовательская ветка от dev 2682d19; NAM/production milestone ниже сохраняется как контекст, не является текущей задачей этой ветки.

- Все находки, карта адресов, гипотезы и доказательства: [docs/legacy_firmware](docs/legacy_firmware/README.md). Реконструированные модули: [sharc-cces/source/legacy_modules](sharc-cces/source/legacy_modules/README.md), полный набор исследовательских C-референсов всех семейств в отдельных .c/.h, без включения в production. [Текущий статус](docs/legacy_firmware/source-completion.md).
- Использовать предоставленную владельцем схему MONO PN_FX Rev. 2B Mod.01 (этот LDR работал на ней) и STM32 исходники как ключ к SPI, пресетам, параметрам, коэффициентам и порядку эффектов. [MONO pinout](docs/legacy_firmware/mono-hardware.md), [параметры и GUI](docs/legacy_firmware/protocol-and-modules.md).
- Первичный разбор LDR: 178884 bytes, 145 blocks, ISA IVT и VISA wrappers, DM handler table 0xB200C, два candidate registration sites с targets 0x125FD0 и 0x12549F. [Binary evidence](docs/legacy_firmware/binary-analysis.md). Полная декомпиляция пока не выполнена.
- Следующий шаг: корректный ISA/VISA disassembly, main/startup, PICR/IMASK, SRU/SPORT/DMA/timer, установить реальные ISR и SPI parser. OWNER hypotheses: SPI в main loop, второй ISR может быть таймером обслуживания LED; Tremolo может стоять до Delay/Early Reflections/Reverb вместо последней позиции GUI. Схема подтверждает DAI LED1G/LED1R/LED2G/LED2R/LED3R; назначения ISR и реальный порядок не доказаны.
- Восстановить цепочку каждого модуля от MCU descriptor до coefficients/state и actual sample processing, включая EQ/PH/FL pre/post относительно IR. Документировать каждую следующую находку и ограничения; не менять production build, NAM, shared protocol и другие ветки без отдельной задачи.

### Дополнение 2026-12-25 — функциональная разметка и feedback

- [Coarse functional map](docs/legacy_firmware/firmware-map.md): reset→125C6A, SPI polling foreground 125ECA vicinity, receive/dispatch candidate 1259BC, foreground update 12AA5E, audio ISR candidate 125FD0, short timer/LED ISR 12549F, dense IOP setup 12D0FA–12D5DD. SW addresses are analysis windows, not proven symbol boundaries.
- [Feedback/LED research](docs/legacy_firmware/feedback-and-leds.md): обязательная часть восстановления — мигание, плавное затухание, PWM/hold/decay, аудио и статусная индикация, TAP/tuner behavior, физический и экранный LED mapping. Short ISR accesses 1408 and 2463; audio ISR tail uses same registers, candidate Timer1/DAI_P14 LED3R pulse service. Verify exact 21489 registers, masks, timing, polarity and signal-dependent state.
- MCU tuner and meters consume separate full-duplex I2S via I2S3ext DMA. Initial PCG/SRU decode establishes shared codec/MCU 48 kHz stereo clocks; tuner 48k/4k switch recovered (ID14 → 126B52, PCG A divider 18/216); exact rate not measured. SPORT1B RX DMA self-chain E49B0→E4BD0 exists; no direct code xref or audio pointer table entry, indirect consumption not found in bounded follow-up and deferred. MCU returns mirrored sample outside tuner. [Audio-link evidence and USB Audio feasibility](docs/legacy_firmware/audio-link-and-usb.md).
- SPI polling supported by status/RX access and loop after IRQ registration. No reads in MCU SHARC SPI send paths; no full 32-bit TXSPI/TXSPIB absolute address literal found in initialized SW image; likely no meaningful runtime MISO replies, indirect/DMA not excluded. READY is separate. Need recover exact SPICTL, SRU2 and dispatch.
- [Eight-stage reconstruction plan](docs/legacy_firmware/reconstruction-plan.md). Stage 1 closed for agreed scope (RX consumer deferred); stage 2 main result obtained: SPI32 direct RXS polling, boot P1I IRQ cleared before runtime, P3I audio/P10I timer mask anchors, separate audio-side B78F1 foreground update flag. Exhaustive indirect registration/PICR proof deferred. [SPI/IRQ](docs/legacy_firmware/spi-and-interrupts.md). Recovered 33 SDRAM command cases DM 660008+ID; [dispatch map](docs/legacy_firmware/command-dispatch.md). Stage 3 core LED behavior recovered: IND_SRC 4/5/6/7 selects BCEDC/BBEAE/E4BE9/E48D0 phases; folded-square width 4194296*min(x,1-x)^2, Timer1 single-width SW pulse, TAP countdown B7B02/772631, peak LED windows B7B04/05/06 and thresholds .0005/.4/.8. .0005 is floor, not decay. [LED reconstruction](docs/legacy_firmware/led-reconstruction.md). Physical polarity/timing, zero-width and exact gating deferred. Stage 4 in progress: [Tremolo reconstruction](docs/legacy_firmware/tremolo-reconstruction.md) — ID10 nested table E4BE2 (7 cases), rate 1e-6+0.0003*(v/127)^2, TAP (1/48)/ms, depth 1.5*sqrt(v/127) inferred, LFO mod 0.0005+20*(1-v/127)^8 plus normalized/threshold. E4BE9/EA phase, waveform paths 12D7C3/12D79C/12D738; exact waveform/state and legacy libm still open. Actual audio multiplication 126693/1266BE with E4BDF/E4BE0; stage order not proven. Partial header-only reference + host sanity PASS, not original comparison. Delay 14 cases DM 77263D..77264A; high/low byte assembly and 772631=24*time_ms, TAP reload 48*time_ms. Milestone B: [Delay control laws](docs/legacy_firmware/delay-reconstruction.md), host sanity PASS, 65536-word ring 77264C, foreground tick nominal24k (B78E5 parity0 -> B78F1). ID32 stores packed tempo DM660005; MCU computes subdivisions. [13 nested tables / 134 entries](docs/legacy_firmware/parameter-case-map.md). [Audio dataflow](docs/legacy_firmware/audio-dataflow.md): 12AA5E calls Delay1270AB/ER12790D/Reverb candidate12ACB7; shared D7EA..D7F5 and ISR mix before final Tremolo gain. Strong evidence ordinary-route Tremolo after DL/ER/RV; alternate modes and exact IR order open. PH/FL confirmed dual slots, EQ B78DA selector. Milestone C: [remaining controls](docs/legacy_firmware/remaining-controls.md) — all remaining module families parameter-level pass; modulation mix/phase/width, signed EQ f/Q, Reverb/ER scalar laws, mono CAB, AMP/PR gains, Gate/CM control arguments, RF coefficients. [Amp banks](docs/legacy_firmware/amp-type-tables.md) 23 selectors, 22*1024 float32 blocks, Flat and two duplicate pairs. Isolated header host PASS 4862 checks; no original comparison. Major open: shared filter helper math (EQ/Preamp), compressor ratio/knee, Chorus type scaling, Reverb time/size/damping/types and extra cases, ER taps, exact Amp/IR transfer. Stage4 still open; then full ISR/IR dataflow. No complete effect algorithms or target comparison. No production changes, full disassembly or target test. USB UAC1 feasible in principle, not implemented.

### Stage4D — Ultima U2 comparative source

- Owner provided [Ultima U2](https://github.com/DIME-TILL-DEATH/ultima_u2_src/tree/d5828215fdbca7ad89335309e34c4568112802b3); [cross-reference](docs/legacy_firmware/ultima-cross-reference.md). Exact 14 amp arrays x128 =1792 float32 words and 18 ER/RV arrays =250 integer words match CP LDR. Shared DSP lineage strongly supported, not complete identity. CP keeps 1024 taps, ER30 active taps (corrected loop count37), 24k time effects and original variant-specific laws.
- First-order LPF/HPF and Gate coefficients/state, Compressor Ratio/Attack/Release recovered using binary and source; MCU KNEE position4 actually release coefficient. Host reference PASS18070 checks, no original LDR execution. Strong preamp tone-stack and PA/output nonlinear fingerprints; Reverb mode setup/runtime addresses mapped from matched tables. No U2 code copied or changed. Next finish shared peaking/shelf and preamp, then dynamics/amp/FL/PH, ER/RV/Delay, CP-only Chorus/Tremolo/RF and ISR. Earlier outstanding statements in milestone C superseded where specified in cross-reference. Production/NAM untouched.

### Stage4E — biquad and dynamics

- [Biquad/dynamics](docs/legacy_firmware/biquad-dynamics-reconstruction.md): 12906A peaking helper and B2,B1,B0,-A2,-A1 packing; master low shelf120Hz slope0.71, six Preamp section arguments. Compressor epsilon actual DM B7E0B/0C=15F79688, sample envelope and makeup0.007 decoded; static Amp/output clip. Header-only host PASS25640 checks, original LDR/target comparison not done. No production changes. Next IR/FIR and selectable module routing, modulation/time state reconstruction.

### Stages5/6 milestone A — hardware FIR and IR transport

- [FIR/IR reconstruction](docs/legacy_firmware/fir-ir-reconstruction.md): actual descriptors E0000/E000E/E001C, 4096+1024+4096 taps, 24-frame blocks; setup127C2A, batch126051, restart126090. Amp input B7E02/B7B40 and result B7DF4; cabinet B7E03/B7B28 and result B7DF3. MONO long IR uses contiguous WAV halves; auxiliary fed evicted primary samples, summed A+C *0.5*IR volume. Ring lengths4119/1047; exact effective impulse separation and timing unmeasured. Boot/preset backing6A002C (99*8192),76602C (99*512); runtime flag/counter660006/7, scale1.19e-7f. Ordinary EQ/PH/FL pre/post slots now straddle Amp/Cab FIR; full CFG, master/Presence, alternate modes open. 29 static LDR/geometry assertions PASS. No production changes. Continue FL/PH, ER/RV, Delay and CP-only modulation state, then full ISR/impulse alignment.

### Stage7A — Flanger, Phaser, Early Reflections

- [Modulation/ER reconstruction](docs/legacy_firmware/modulation-er-reconstruction.md): FL 2048-float ring, one fractional tap, triangle/65536 sine table, feedback and ramp. PH all-pass recurrence and raw wire v+3 iterations plus fixed section =4+v, GUI displays4+2*v (raw send verified). Source-assisted cores; full original FL/PH comparison open. ER B7E7E 16384-float ring, 3 diffusion sections, 30 weighted taps, shared output offset16377, exact early1 address match without input*4. Actual 236-instruction limited VISA interpretation vs mathematical network, ten synthetic states max out 5.6324376052074854e-8, max ring 5.960464477539063e-8, plus fixture. Host C PASS3935, isolated header and reproducible JS verifier. No target/40-bit precision or production changes. Next Reverb mode-specific network and Delay.

### Stage7B — Reverb and Delay static sample-level checkpoint

- [Reverb reconstruction](docs/legacy_firmware/reverb-reconstruction.md): all seven setup/runtime modes; Default separate network, Hall/Room/Plate/Gate-Reverse/Spring source-assisted; 72/73 distinct per-mode coefficient magnitudes match U2 in actual CP initialized SW. Ring196608 words, pre-delay16384; mode tap/segment/injection state and Spring time helper mapped. Exact signs/order, Default and Spring math and full executable networks open.
- [Delay core](docs/legacy_firmware/delay-core-reconstruction.md): active period N, two fractional reads, three reverse fades, HPF and LPF independently update feedback (LPF overwrite), float ring write and tails/ramp anchors. Exact phase generation, state transitions and original comparison open. No new C kernels or tests for this milestone; Stage7A host/interpreter results remain distinct. Owner requested stop before context exhaustion; next bounded task implement/verify Delay core, then Reverb mode-by-mode. No production/NAM/STM32 changes.

### Stage7C — Delay core and owner-approved fix

- Owner explicitly classifies original Delay HPF/LPF overwrite as defect; normal reconstructed entry uses serial HPF→LPF, original overwrite diagnostic only. [Delay core](docs/legacy_firmware/delay-core-reconstruction.md) implements explicit fractional taps, Reverse fades, separate histories, pan/mix, cursor and ring update, 24k coefficient helper (48000 literal). No change to other behaviors or production. Restricted original SW1271D7..127337 interpreter 40 cases max 3.0965266129001634e-8 (four modulo calls abstracted), actual C fixture and corrected 8192-tick impulse; host PASS34536 normal and ASan/UBSan. Phase/table, hold/tails wrapper and actual remainder helper remain open. Next Reverb mode kernels.

### Stage7D — Reverb six mode networks verified in restricted VISA windows

- [Reverb](docs/legacy_firmware/reverb-reconstruction.md): six mathematical sample kernels types1..6 compared with actual initialized SW parcels,66 synthetic single-tick states, max output2.3301746199244633e-7 and full-ring4.76837158203125e-7. Five mode layouts x128 explicit Size scales (640 runs,61440 exact words); Spring Time128x7 max6.424988241438001e-8. Plate A10/B11 active taps independently confirmed22 probes; Spring44/127 folded with input gain10. Ring196608 words, real original modulo decoded. Saved JS reference/interpreter and six C fixtures. No compiled Reverb C port, Default type0, full outer wrapper, 40-bit target parity or target execution. Next translate six verified networks into isolated C and test fixtures/long impulses, then Default and wrapper. Context checkpoint; no production/NAM/STM32 changes.

### Stage7E — six Reverb C cores

- [Reverb](docs/legacy_firmware/reverb-reconstruction.md): C99 types1..6, CP layout and Spring time, explicit controls/phase. Original sequential window1024 ticks/mode (6144 total) retained ring state with harness phase/cursor, aggregate/endpoint comparisons; initial longer interpreter attempt timed out. GCC and ASan/UBSan PASS11797275, single-fixture outputs exact for tested seed, max ring2.98023224e-8, max sequential aggregate9.00053419e-6, five layout fingerprints, 18 host impulses each393216 ticks (2 wraps). No long original IR parity, CCES or hardware. Next separate Default type0 and outer wrapper. No production/NAM/STM32 changes.

### Stage7F — Reverb Default sample core

- [Default](docs/legacy_firmware/reverb-default-reconstruction.md): 16*28778 comb lines,8*9910 all-pass,539728 float words,256-word writable short input delay, phase/cursor, ordinary g_i and alternate DM78266F nonzero g=-1 feedback. Flag source unresolved; preserve behavior. Original SW12AD26..12AF03 plus12B08A..17E, 12 states max out2.9333591278213333e-8, max ring5.960464477539063e-8; two1024-tick original sequences. Isolated C with explicit synthetic lengths/gains PASS2290616 both GCC and ASan/UBSan, exact fixture/aggregate metrics for tested states. Previous six mode interpreter regression PASS after extension. All seven C sample cores now exist. Default original coefficient init12ABA6/12AAEC/12AC88/12AB60 and common Reverb/Delay outer wrappers still open; next continue these, then Chorus/Tremolo/RF and full chain. No CCES/target or production/NAM/STM32 changes.

### Stage7G — common Reverb input and advance

- [Reverb](docs/legacy_firmware/reverb-reconstruction.md): shared PreDelay12ACEA..12AD26 writes doubled input before read, masked16384-word ring, cursor decrement, 129*v ticks, gains782667/666. Original48 cases/786432 ring cells exact. Types1..6 post-core phase/cursor12B4CD..12B4F5 reset above2, modulo196608, verified36 cases (final delayed cursor store checked statically). C helpers PASS983336 normal+ASan/UBSan, impulse alignment. Default internal phase period1 before processing. Next Default coefficient init and full wet/enable/tails/mode-change wrapper, Delay wrapper, Chorus/Tremolo/RF. No production/NAM/STM32 changes or CCES/board test.

### Stage7H — connected Delay/Reverb half-rate runtime

- [Time runtime](docs/legacy_firmware/time-runtime.md): owner requests reduced Reverb tests; Default Size exponent/active lengths, negative g=-exp(log(.001)*L/Fs/T), T=60^n-.97, damping, common controls. 8 size exponents/192 lengths/384 gains max5.992e-8, five damping comparisons max3.553e-8 (math helper/MANT abstractions). Delay phase+hold, D2 residual correction, high/low update, shared Tails and B7911 override state branches; 8+24+50+24 original cases max0 (clear calls abstracted). Wire Tail0=On,1=Off; preserve clear-only-negative crossing, RV fade clear Default only; type clears both long allocations. Combined C reference PASS461249 normal+ASan/UBSan. No bit-exact libm, full SPI adapter, 48k ISR send/return filtering/interpolation/mix or hardware. Next trace ISR and finish both module control adapters; no production/NAM/STM32 changes.

## Stage7I — Delay/Reverb full-rate return (2026-12-26)

[Evidence and API](docs/legacy_firmware/time-return.md). ID7 0..12, ID8 0..13 connected in legacy_time_ports.h; exact64 FIR words, held-sample 48k HPF->LPF->FIR, parity sends and dry/wet final mix with separate DL return. Original FIR12 exact, filter12/dry12/mix4 max2.146e-8; host PASS4496 normal+ASan/UBSan. Owner requests reduced RV tests. Remaining raw override/alternate/latch and B78D8 producers, preset/boot, async scheduling, target performance. No production or STM32/NAM changes. Continue ER and other modules after bounded flag review.

### Compute budget — owner decision 2026-12-26

[Compute budget](docs/legacy_firmware/compute-budget.md), [reproducible model](sharc-cces/tests/legacy/estimate_compute_budget.mjs): record C and optimized cycles/frame48k for every recovered module. 400MHz/48k=8333.333, DEV_BOARD real Fs=48828.125 gives8192; Historical isolated Full simulator avg8221.375/max8221.84375 superseded for planning by dev 0d772f8 hardware folded handler peak230444/32=7201.375, real DEV_BOARD spare31700 cycles/block, <=5485 to10% reserve minus untimed overhead. Lite scalar8–14k/optimized1.8–3.5k are unmeasured planning scenarios. Existing subset C3391–6259, optimized810–1729 excluding platform/ext; ext4–12/access and platform200–500 scenario1332–3195. Full current handler+optimized subset/ext is effectively at raw 400MHz/48k deadline even in optimistic case; actual DEV_BOARD exceeds; cabinet-only FIRA promising (not tested), 4096/8192 mono SRAM ~8255/16510 words before extras, dev MAP estimated18443 words free without baked image; measure concurrent FIRA and NAM. Lite optimized+subset scenario3132–6695, missing CH/TR/RF and other paths. FIRA/SDRAM/transition separate, not free. No new CCES/hardware measurement, no production changes; keep cost rows and assumptions updated with next effect work.

### Preset bank and accelerator plan — owner decision

[Preset memory](docs/legacy_firmware/preset-memory.md): MONO/STEREO/DEV_BOARD schematics MT48LC16M16 physical32 MiB, currently only50 KiB cold staging window qualified partially; all100 slots can store N2P1 Full50556 bytes + float IR32768 +1024 =84348 bytes each (8.0441 MiB total). 84 KiB fixed slots proposed (8.203125 MiB), after staging and known3.4427 MiB reference effect allowance ~20.3054 MiB remains. Active NAM/IR hot SRAM, one working state, persistent source STM32-side; copy/validate/load/reset and safe fade, no instantaneous switch claim (prewarm cost). Preserve FIRA Cabinet8192; evaluate IIRA for stationary EQ/Preamp/Master/Presence versus SIMD B32, separate resource and concurrent deadline/latency measurements. Planning docs only, no dev/production/LDF/protocol changes.

### Stage7J — ER connected reference and routing correction

[ER port](docs/legacy_firmware/er-port-reconstruction.md): ID17 Mix/Size, disabled foreground zero publish/core frozen, FIR64-only stereo 48k return, dry/mix and B78D8 conditional .0001 ramp. Both ER/RV sends add both Delay slots to each branch; corrected prior adapter, final mix unchanged. Original restricted windows 56 cases max 0; C tests updated but not built this session. Budget ER 786–1288/133–278 C/optimized cycles/frame (estimates). Next FL/PH original-window checks and adapters; no production changes. Preset/accelerator plan retained.

### Stage7K — FL/PH sample windows and wire ports

[Modulation ports](docs/legacy_firmware/modulation-port-reconstruction.md): 6 HPF/phase states, 8 FL +8 PH sample/ramp/feedback states, max0, FL full rings16384; sine lookup/epilogue abstracted, no LED path. ID13/ID6 0..7 adapters and host test source, C build not run here. FL45–90/20–45, PH8 99–177/44–88 C/optimized cycles/frame estimates. Next Chorus, Tremolo/RF; preset/accelerator plan and production unchanged.

### Stage7L — Chorus normal modes

[Chorus](docs/legacy_firmware/chorus-reconstruction.md): GUI wire0..5 -> internal1..6; four normal modes1..4 implemented, 24 original states / 49152 ring cells max0, 108 control branch checks (explicit normalization), new C test source not built. Mono HPF A, both dry from B, 2 complementary triangle or3 shifted sine taps, phase/cursor/ramp. Detune and MidSide Dub remain open. C/opt estimates70–125/28–65 (2 taps),95–165/40–85 (3); original table/ring allowance increases to1037648 known reference words, 100 Full slots still fit. Owner wants per-effect .c/.h and shared utilities after reconstruction, math-preserving separate milestone. Next finish CH5/6, then TR/RF. No production changes.

### Stage7M — all six Chorus modes

[Chorus](docs/legacy_firmware/chorus-reconstruction.md): Detune4 weighted taps, BC6C2 read-only sqrt triangular amplitude window (2048 startup words exact with sqrt abstraction), MidSide fixed HPF/LPF cascade after ordinary HPF, retained C0061 offset (preserve across modes). 24 normal +12 Detune +8 MidSide sample states, 114688 ring/window cell comparisons,108 controls,2048 startup window values, max0 all groups. C reference all6, host source extended but not compiled here. Detune125–215/55–105, MidSide75–135/30–65 C/optimized cycles/frame estimates. Memory allowance unchanged1037648 words; next TR/RF and later modular refactor. No production/NAM/STM32 changes.

Stage7M host validation follow-up: GCC C99 -O2 -Wall -Wextra -Werror -ffp-contract=off, and -O1 -g ASan+UBSan, both executed PASS58454. Exact source header/test blobs 05d73f3fa1bf7590d5c91d369073b062c1781553 / df62198a42e21e2a4961a68ccf82b5fe725a1ac7. The container could not resolve raw.githubusercontent.com, so used matching local source copies and only the identical used helper definitions from existing dependencies, not full repository build. Added six LDR-derived fixtures, all ring cells, phase/ramp/cursor/held_mod; output and write tolerance1e-7. Corrected MidSide LPF a1 hex literal to 0x1.3cbbeep-1f (exact word3F1E5DF7) before test. No target validation or cycle measurement. Historical uncompiled statements above superseded for Chorus only.

### Stage7N — Tremolo sample completion


Stage7N: [Tremolo complete sample reference](tremolo-reconstruction.md), all3 waveforms and all7 wire controls, ordinary ISR skips disabled phase, gains1, late after DL/ER/RV. 144 original states/1296 comparisons max0 (math helpers abstracted); GCC and ASan/UBSan PASS99498 exact local source copies. Sin and Saw math expensive in C; separate LUT optimization projection. Budget and memory updated. Next RF. Production unchanged.

### Stage7O — Resonance Filter core and modulation


Stage7O: [Resonance Filter](resonance-filter-reconstruction.md), executable C core LPF/HPF/BPF, LFO Tri/Rand variants, Dyn and Ext, all15 wire controls. 216 original states/3672 comparisons max5.96e-8, 69 random-refresh calls with supplied synthetic RNG words; exact legacy rand sequence unresolved (explicit callback). C host PASS1523 normal and ASan/UBSan, exact local header/test and used dependency helpers; no full repo/target build. Correct Lo freq minimum .001, original negative dry term and signed detector retained. Budget100–180/45–100 C/optimized per frame, RNG refresh extra. Next exact RNG then dynamics/amp/preamp/EQ/Cab integration. No production changes.

### Owner provisional Full product profile


**Решение владельца (2026-12-26): предварительный профиль A2 Full.** Fixed Noise Gate → FX PRE (Off/CM/RF/CH/FL/PH/EQ) → NAM A2 Full → IR player (8192 FIRA target) → FX POST (same selection) → one spatial slot (Off / DL+ER / one RV mode). Spatial position after POST, duplicate FX, channel adaptation are planning assumptions, not frozen product requirements. Do not sum every legacy effect for Full as a product target; retain all-effects scenario for historical/Lite sensitivity only. Continue reconstruction of ALL legacy modules. [Slot profile and budget](docs/legacy_firmware/full-slot-profile.md).

### Stage7P — Gate and Compressor wire/sample ports


Stage7P: [Gate and Compressor](dynamics-port-reconstruction.md), full valid-wire adapters and existing sample kernels, 720 Gate states/2880 checks and210 CM states/420 checks max0 (CM log/exp abstracted), C host+sanitizers PASS1808 exact new local source copies + used identical helper definitions. Gate detector advances during ordinary bypass, reopening can leave negative gain (preserve, flag for production decision). CM pos4 Release, bypass freezes envelope. Estimates unchanged18–40/8–18 and190–560/75–195 C/optimized. Next RF RNG and EQ/Preamp/PA/Cab, no production changes.

### Stage7Q — EQ and potential legacy defects


Stage7Q: [DF-II cascade and parametric EQ](docs/legacy_firmware/eq-port-reconstruction.md), exact original state/packing loop 72 states/648 checks and ordinary post-cut route32/416, max0. ID9 gain/cuts/placement and ID22 signed controls, pre/post only moves 5 bands; cuts remain post, post history advances even bypassed. C host test source not yet compiled. Presence/Master/Preamp share DF-II helper, remaining routing/nonlinear/controls to close. [Potential defects](docs/legacy_firmware/legacy-bugs.md), owner prioritizes algorithm recovery over detailed budget. No production changes.

**Решение владельца (2026-12-26):** сейчас приоритет — восстановление алгоритмов, не оптимизация и не детальный пересчёт A2 Full/Lite. Для новых модулей достаточно грубой инженерной оценки текущего/оптимизированного cycles/frame; подробные измерения, contention и slot enumeration qualification отложены. Фиксировать старые странности и потенциальные баги в [legacy-bugs.md](docs/legacy_firmware/legacy-bugs.md); не исправлять автоматически, кроме уже согласованного Delay HPF→LPF. Noise Gate: сброс детектора при non-increasing magnitude и отрицательный gain при retrigger отмечены отдельно. Продолжить все legacy модули.

### Stage7R — Preamp and Amp banks


Stage7R: [Preamp nonlinear and Amp bank selection](docs/legacy_firmware/preamp-port-reconstruction.md): six DF-II sections in memory order, input Gain, asymmetric clipping (positive .21697 / negative -.7117 threshold), output Volume and monitor; 84 original states/168 comparisons max0 (division abstracted), ID26 adapter. All23 ID23 bank cases checked including 2048 scaled words (types2/3 all1.5) and Flat no-copy; 23552 word comparisons exact. C test source not compiled. PA/cab full route, Master/Presence, exact RNG remain open. Rough Preamp135–300/55–120 cycles, no detailed budget recalculation.

### Stage7S — Cabinet and PA ordinary FIR path


Stage7S: [Cabinet/PA ordinary route and FIR software exchange](docs/legacy_firmware/fir-exchange-reconstruction.md). ID11/3 adapters, PA enabled Master→clip→Level→compensation, Flat selects current stage vs delayed FIR; cabinet enabled updates input then dry/wet selects, disabled holds latch. Original exchange8 states/74680 comparisons, route96/288, PCM27, all zero error (accelerator outputs supplied, divide abstracted). C source/test not compiled. Separate chronological IR8192 oracle NOT proven original alignment. FIRA target and alternate routes remain open; no production changes or detailed budget recalculation.

Stage7T: [Master EQ and Presence](docs/legacy_firmware/master-presence-reconstruction.md), separate 3+1 DF-II stages, ID9 pos7–11, mid high/low byte transaction; 404 original argument states/1616 checks max0 (coefficient helpers abstracted). Shelf/peak mathematical coefficients source-assisted, alternate placement/fades unresolved; new C test not compiled. Rough 60–120/25–55 Master, 20–40/8–20 Presence cycles. No production changes.

Stage7U: RF integer RNG recovered: seed low32=seed-1, high32=0, 64-bit LCG, masked high-word return, reseed per RF refresh. 360 transitions/189 seed windows/1458 checks max0, opcode-checked local overrides, stack/ABI excluded. Original-provider wrapper added, injected callback retained. C fixture test not compiled. [Evidence](docs/legacy_firmware/resonance-filter-reconstruction.md). No production changes.

### Stage8A — завершение модульных исходников

Stage8A: [modular source completion](docs/legacy_firmware/source-completion.md). 21 former reference headers -> 20 module/utility .c/.h pairs plus generated PA bank asset, 222 existing function bodies and 3 tables preserved, all16 effect/filter stages plus output utility. Added exact22528-word PA bank source and reproducible pinned-LDR generator, LFO startup factory (libm substitute), 23-program isolated host Makefile. All three CCES source entries exclude legacy_modules; production/NAM/STM32 unchanged. Remaining FIRA alignment, full ISR/preset routing, original math precision and target qualification explicitly open. Historical header-only compiler commands apply only to old snapshot; use Makefile now. No detailed budget recalculation.

Stage8A host PASS: [GitHub Actions run 51938973193](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/actions/runs/51938973193) on `93b4761`, all21 translation units, all23 C99 test programs and all23 ASan+UBSan test programs successful. First run's transitive string.h dependency fixed in test sources only. No target execution. [Source completion and qualification](docs/legacy_firmware/source-completion.md).

## Сохранённый контекст интеграции NAM (из dev)

> **Этап 1.** В основную сборку добавлены размещение A2-Full и конфигурация SDRAM. [Карта и проверка](docs/nam/production-memory.md). Сборки Debug, Release и SDRAM подтверждены владельцем. Обе MAP проверены. Инициализация SDRAM и тест 12789 слов на DEV_BOARD подтверждены. Повторный READY и SDCLK 100 МГц подтверждены. Открыты проверка DXE и [отложенная проверка холодного старта AK4621 через READY](docs/sharc-dsp.md). Изолированный результат ниже относится к предыдущему этапу.

## Репозитории и правила

[cp100fx-SHARC](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC), kernel milestone branch `feature/nam-a2-full-streaming`, [PR #5](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/pull/5), integration base dev. [STM32 pangaea_cp100fx](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx). Shared protocol changes coordinated in both repos. [AGENTS.md](AGENTS.md), [ROADMAP.md](ROADMAP.md), [docs](docs/README.md). Owner runs CCES/target; do not claim new validation or repeat tests without touched code/concrete fault.

## Аппаратная база

DEV_BOARD PN_EB_V1A audio confirmed at Audio_poth_work and after an MCU reset in SDRAM. CLKIN 25 MHz; MCLK DAI_P08, BICK DAI_P06, LRCK DAI_P09; ADC SDTO DAI_P10 → SPORT3 RX/DMA, SPORT0 TX/DMA → DAI_P20 DAC SDTI; jumper XP2-43 ↔ XP2-30. Standalone master/expression gain, not bit-exact bypass. MONO/STEREO retain legacy mapping and STM32-controlled boot. [Pinout](docs/board-pinout.md), [protocol](docs/sharc-dsp.md). Keep SPORT/DMA, audio routes and 32-frame block.

## Подтверждённый результат

```text
NAM A2 full-pipeline target test
magic=0x4e414d46 build_id=0x46554c31 status=2 stage=6 checks=17444
failure_code=0 frame=1256 layer=0 channel=0 expected=0 actual=0 max_error=1.19209289e-07
MODE1 before=0x01011800 after=0x01011800
blocks=40 cycles/block min=263084 avg=263084 max=263099
cycles/sample min=8221 avg=8221 max=8222 (32-frame call, wrapper included)
A2 full-pipeline target test: PASS
```

1280 samples + 1280 replay, independent chronological Core-order oracle, outputs and all 184 layer activations at block boundaries, long-wrap, reset, MODE1 preserved. Raw budget 294912 cycles/block, worst observed spare 31813 (10.79%). HX ADSP-21469 reference 8144 cycles/sample, indicative only. Synthetic model, masked IRQ. Not physical-board NAM or production deadline proof.

map(2): 187 NW kernel + 362 NW ABI words; 198 scratch, 696 MODEL, both hot pools 32768 words reserved, topology uses 30218/32586. X=0xC0004, AL=0xC000C. N2P1 12639 words / 50556 octets. Block 2 remainder used 22611 incl fixture and ABI, free 9205. External memory unused. [Full results](docs/nam/a2-full-sharc-plan.md), [PASS commit](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/commit/84d6aab87df4ce4ecc4e345b2d480af933244413), [map commit](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/commit/b01bc07e191fd6696a3228c5e411615795f15c47).

## Основная сборка

Debug/Release/SDRAM link `sharc-cces/source/nam/pipeline/` via `sharc-cces/cp100fx.ldf`. Debug/Release use internal staging. SDRAM is an explicit standalone JTAG configuration with MS0 qualification. No active NAM inference or model transport. The original C reference, N2 loader and scalar code are host-only. ABI masks interrupts.

Host checks passed with `make -C sharc-cces/tests/nam test` and `make -C sharc-cces/tests/nam sanitize-ubsan` (4 C programs, 20 Python tests, emulated registers and memory). The audio and protocol host tests also passed. No CCES toolchain or production MAP in this workspace.

Removed isolated projects/harnesses, fixture generator, runner, failed ring-SIMD and dependent microkernel/streaming-layer experiments. All original evidence and sources in [pinned pre-cleanup history](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/tree/b01bc07e191fd6696a3228c5e411615795f15c47). Cleanup is not a new target build or run.

## Следующие задачи

1. [Application memory layout](docs/nam/production-memory.md) implemented in source. Owner confirmed Debug build on `0b77312`. Fixed SDRAM cc0020 (undefined `pSDSTAT0`) using ADSP-21489 IOP 0x1803. Owner reported Release and SDRAM builds without errors or warnings. Both XML maps passed symbol checks. SDRAM moves 12789 words out of Block 2, leaving 31232 words in mem_block2_pm32_rest. Direct DXE checks and board qualification pending. DEV_BOARD and STEREO schematics agree on MS0. DEV_BOARD initially returned BUSY (5) before SDRAM setup. D2 confirmed -4B (400 MHz). Check D4 timing grade. Confirmed EPCTL=0xF1 (B0SD set), SDSTAT0=8 on entry. SDCTL/SDRRC preset observed before ___lib_setup_c. Standalone SDRAM now handles the exact DEV_BOARD preset destructively. Owner confirmed first READY (2) on 29ea80e with all 12789 words passing. Repeat READY and 100 MHz SDCLK on R5 confirmed. Resetting STM32 after SHARC started restored audio. Verify [active-low audio READY](docs/sharc-dsp.md) with the matching STM32 dev firmware in both startup orders and after a DXE reload. Then profile A2-Full and target at most 7000 cycles/sample before measuring the integrated audio callback with IRQ/DMA.
2. Review IRQ/ABI ownership and interrupt dispatch. The isolated bridge masks interrupts, assumes scalar primary-register C entry and is non-reentrant. Do not mask an entire audio block blindly.
3. Coordinate STM32 transport and word order; validate host topology and complete target image before writing hot memory. Load/reset/activate outside callback, no concurrent mutation; safe bypass/failure handling.
4. Verify integrated Release map and trained-model parity; measure complete 32-frame callback with ISR/DMA contention in simulator and on DEV_BOARD, no underrun/overrun and measured headroom. Production integration is a separate milestone; isolated PASS does not close the production gates.

## Legacy reconstruction closure / DSP migration (2026-12-26)

По решению владельца цель — восстановить характер звучания, а не побитовую идентичность. Все 16 семейств обработок восстановлены и проверены на host; 23 C-теста и sanitizer-прогоны PASS в исследовательском снимке `a3fd07b`. Порядок Audio ISR дополнен анализом CAB_CONFIG: 64 комбинации, 584 проверки. Исследование закрыто в необходимом для переноса DSP объёме. Остаточные вопросы полной дизассемблировки ISR/IRQ/служебных веток, аппаратной FIR-задержки и исходных пограничных состояний не объявляются восстановленными. Дальнейшая интеграция ведётся в [feature/legacy-dsp-modules](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/tree/feature/legacy-dsp-modules), на основе feature/dsp-module-framework; [Audio ISR](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/blob/feature/legacy-dsp-modules/docs/legacy-audio-isr.md), [интеграция](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/blob/feature/legacy-dsp-modules/docs/legacy-fx-integration.md). Исторические тесты и исходники этой ветки сохранены как reference, не включаются в новый production graph. Target qualification, listening, SDRAM/accelerators and preset/control migration remain open.

