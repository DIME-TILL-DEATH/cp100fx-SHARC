# HANDOFF — CP100FX SHARC

## Текущая цель ветки legacy-firmware-analysis

Восстановить насколько возможно исходный код **оригинальных модулей обработки MONO** по STM32 LDR `Pangaea_CP100FX_1.ldr` (blob 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6), а не реализовать новые эффекты. Отдельная исследовательская ветка от dev 2682d19; NAM/production milestone ниже сохраняется как контекст, не является текущей задачей этой ветки.

- Все находки, карта адресов, гипотезы и доказательства: [docs/legacy_firmware](docs/legacy_firmware/README.md). Реконструированные модули: [sharc-cces/source/legacy_modules](sharc-cces/source/legacy_modules/README.md), частичные header-only references Tremolo и Delay, без включения в сборку.
- Использовать предоставленную владельцем схему MONO PN_FX Rev. 2B Mod.01 (этот LDR работал на ней) и STM32 исходники как ключ к SPI, пресетам, параметрам, коэффициентам и порядку эффектов. [MONO pinout](docs/legacy_firmware/mono-hardware.md), [параметры и GUI](docs/legacy_firmware/protocol-and-modules.md).
- Первичный разбор LDR: 178884 bytes, 145 blocks, ISA IVT и VISA wrappers, DM handler table 0xB200C, два candidate registration sites с targets 0x125FD0 и 0x12549F. [Binary evidence](docs/legacy_firmware/binary-analysis.md). Полная декомпиляция пока не выполнена.
- Следующий шаг: корректный ISA/VISA disassembly, main/startup, PICR/IMASK, SRU/SPORT/DMA/timer, установить реальные ISR и SPI parser. OWNER hypotheses: SPI в main loop, второй ISR может быть таймером обслуживания LED; Tremolo может стоять до Delay/Early Reflections/Reverb вместо последней позиции GUI. Схема подтверждает DAI LED1G/LED1R/LED2G/LED2R/LED3R; назначения ISR и реальный порядок не доказаны.
- Восстановить цепочку каждого модуля от MCU descriptor до coefficients/state и actual sample processing, включая EQ/PH/FL pre/post относительно IR. Документировать каждую следующую находку и ограничения; не менять production build, NAM, shared protocol и другие ветки без отдельной задачи.

### Дополнение 2026-12-25 — функциональная разметка и feedback

- [Coarse functional map](docs/legacy_firmware/firmware-map.md): reset→125C6A, SPI polling foreground 125ECA vicinity, receive/dispatch candidate 1259BC, foreground update 12AA5E, audio ISR candidate 125FD0, short timer/LED ISR 12549F, dense IOP setup 12D0FA–12D5DD. SW addresses are analysis windows, not proven symbol boundaries.
- [Feedback/LED research](docs/legacy_firmware/feedback-and-leds.md): обязательная часть восстановления — мигание, плавное затухание, PWM/hold/decay, аудио и статусная индикация, TAP/tuner behavior, физический и экранный LED mapping. Short ISR accesses 1408 and 2463; audio ISR tail uses same registers, candidate Timer1/DAI_P14 LED3R pulse service. Verify exact 21489 registers, masks, timing, polarity and signal-dependent state.
- MCU tuner and meters consume separate full-duplex I2S via I2S3ext DMA. Initial PCG/SRU decode establishes shared codec/MCU 48 kHz stereo clocks; tuner 48k/4k switch recovered (ID14 → 126B52, PCG A divider 18/216); exact rate not measured. SPORT1B RX DMA self-chain E49B0→E4BD0 exists; no direct code xref or audio pointer table entry, indirect consumption not found in bounded follow-up and deferred. MCU returns mirrored sample outside tuner. [Audio-link evidence and USB Audio feasibility](docs/legacy_firmware/audio-link-and-usb.md).
- SPI polling supported by status/RX access and loop after IRQ registration. No reads in MCU SHARC SPI send paths; no full 32-bit TXSPI/TXSPIB absolute address literal found in initialized SW image; likely no meaningful runtime MISO replies, indirect/DMA not excluded. READY is separate. Need recover exact SPICTL, SRU2 and dispatch.
- [Eight-stage reconstruction plan](docs/legacy_firmware/reconstruction-plan.md). Stage 1 closed for agreed scope (RX consumer deferred); stage 2 main result obtained: SPI32 direct RXS polling, boot P1I IRQ cleared before runtime, P3I audio/P10I timer mask anchors, separate audio-side B78F1 foreground update flag. Exhaustive indirect registration/PICR proof deferred. [SPI/IRQ](docs/legacy_firmware/spi-and-interrupts.md). Recovered 33 SDRAM command cases DM 660008+ID; [dispatch map](docs/legacy_firmware/command-dispatch.md). Stage 3 core LED behavior recovered: IND_SRC 4/5/6/7 selects BCEDC/BBEAE/E4BE9/E48D0 phases; folded-square width 4194296*min(x,1-x)^2, Timer1 single-width SW pulse, TAP countdown B7B02/772631, peak LED windows B7B04/05/06 and thresholds .0005/.4/.8. .0005 is floor, not decay. [LED reconstruction](docs/legacy_firmware/led-reconstruction.md). Physical polarity/timing, zero-width and exact gating deferred. Stage 4 in progress: [Tremolo reconstruction](docs/legacy_firmware/tremolo-reconstruction.md) — ID10 nested table E4BE2 (7 cases), rate 1e-6+0.0003*(v/127)^2, TAP (1/48)/ms, depth 1.5*sqrt(v/127) inferred, LFO mod 0.0005+20*(1-v/127)^8 plus normalized/threshold. E4BE9/EA phase, waveform paths 12D7C3/12D79C/12D738; exact waveform/state and legacy libm still open. Actual audio multiplication 126693/1266BE with E4BDF/E4BE0; stage order not proven. Partial header-only reference + host sanity PASS, not original comparison. Delay 14 cases DM 77263D..77264A; high/low byte assembly and 772631=24*time_ms, TAP reload 48*time_ms. Milestone B: [Delay control laws](docs/legacy_firmware/delay-reconstruction.md), host sanity PASS, 65536-word ring 77264C, foreground tick nominal24k (B78E5 parity0 -> B78F1). ID32 stores packed tempo DM660005; MCU computes subdivisions. [13 nested tables / 134 entries](docs/legacy_firmware/parameter-case-map.md). [Audio dataflow](docs/legacy_firmware/audio-dataflow.md): 12AA5E calls Delay1270AB/ER12790D/Reverb candidate12ACB7; shared D7EA..D7F5 and ISR mix before final Tremolo gain. Strong evidence ordinary-route Tremolo after DL/ER/RV; alternate modes and exact IR order open. PH/FL confirmed dual slots, EQ B78DA selector. Next Chorus/Flanger/Phaser/EQ parameter laws and complete ISR/IR dataflow. No complete Delay algorithm or target comparison. No production changes, full disassembly or target test. USB UAC1 feasible in principle, not implemented.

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
