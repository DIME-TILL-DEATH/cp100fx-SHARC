# HANDOFF — CP100FX SHARC

Рабочая база dev, текущий этап feature/legacy-dsp-modules (based on feature/dsp-module-framework). [SHARC repo](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC) и [STM32 dev](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/tree/dev). Правила [AGENTS.md](AGENTS.md), план [ROADMAP.md](ROADMAP.md), [индекс](docs/README.md).

## Парное управление STM32

[SPI v1](docs/spi-control-v1.md) обслуживает SYS, MASTER и NAM через [отдельные обработчики](docs/control-architecture.md). Парная STM32 feature/dsp-spi-control загружает /NAM/*.n2p1 или *.bin. Модуль 02 принимает 527 блоков A2-Full, сверяет CRC и адреса до остановки сети. При ACTIVATE один комплект банков перезаписывается в OFF, затем 224 блока прогрева на входном сигнале и четыре блока плавного включения. Автоматического отката и повторной загрузки с карты после сброса нет.

На хосте проверены два синтетических профиля, ошибки и смена весов с подменой ASM и периферии. Далее Refresh и Clean в CCES, Release без baked и profiling, новая MAP (оценка cp_dma 504/512 слов до выравнивания), LDR для каждой платы. Измерить READY, время до звука и бюджет ISR с обменом при работающей модели. Ниже приведены результаты предшествующих аппаратных испытаний.

## Подтверждённый результат

DEV_BOARD PN_EB_V1A, ADSP-21489 -4B, 400 MHz, CLKIN 25 MHz, fs 48828.125 Hz, 32 frames, 262144 cycles/block. MCLK DAI_P08, BICK P06, LRCK P09, ADC SDTO P10 → SPORT3 RX DMA, SPORT0 TX → P20 DAC, XP2-43 ↔ XP2-30. STM32 I2S3 slave. Standalone JTAG, active-low persistent READY DAI_P07 → PC15, codec PDN PB8 held low until READY; see [protocol](docs/sharc-dsp.md). Production MONO/STEREO retain legacy boot/runtime SPI.

- [Baked A2-Full](docs/nam/audio-isr.md) Peavey 5150 Full N2P1 E9506891: owner good audio, status 2, 1125746 blocks after warm restart (~737.77 s of nominal audio), all measured deadline/DMA/MODE1/clip counters zero. Worst observed near-return body across both runs 230444 cycles/block (7201.38/sample), 31700 spare (12.09%); to retain 10% reserve allow ≤5485 additional measured cycles less dispatcher overhead. First single anomaly did not recur; cause unknown. Not vector-to-RTI WCET.
- [MAP verified](docs/nam/production-memory.md): code+ABI 538 NW, scratch 198, MODEL 696, ABI 51, DMA 400 words, pools 32768 each reserved, baked+workspace 25428/31232 words, 5804 free. Removing fixture leaves calculated 18443 words in Block 2 rest. No external allocation; stack/heap LDF lengths 7852/8190, actual usage unmeasured.
- [Trained parity/ABI](docs/nam/trained-abi.md): isolated trained v3 on bbee023, 672 blocks, max folded 227805 cycles, max error vs baseline 6.14673e-8, no MODE1 failures; scheduled bit-identical. Folded only in normal build, baseline/scheduled comparison-only.
- [SDRAM](docs/nam/production-memory.md): standalone destructive 12789-word MS0 test passed; 100 MHz SDCLK measured at R5. Production timing/part qualification and cold paired startup not closed. Warm restart result uses internal SRAM only.

## Build and ownership

CCES 2.12.1, Debug/Release internal staging, SDRAM test with external staging. Checked-in test defines off; ordinary audio gain-only until the first SPI activation. For listening set CP100FX_NAM_AUDIO_TEST=1 in Release C and generate ignored fixture with prepare_audio.py. Comparative flags separate. Permanent audio_perf always on. One audio ISR, control polling; load/reset/prewarm before inference, no concurrent mutation. The paired build exposes coherent performance snapshots to STM32.

## Current branch: DSP module framework

Static stereo float32 chain and NAM module implemented in source; [contract and tests](docs/dsp-module-framework.md). Baked startup preserved; hard enable/disable at block boundaries, 4-block ramp and 224 live-input warm blocks on re-enable, no runtime foreground raw call. Default no-model stays integer gain-only. Focused host lifecycle tests (with/without model, GCC and UBSan) passed; new CCES build/MAP/target acceptance pending; prior audio numbers remain historical.

## Холодный старт и отладка

[Последовательность](docs/sharc-dsp.md) согласована с STM32 `feature/dsp-spi-control` для DEV_BOARD и MONO. Владелец добавляет в STM32 `Pangaea_CP100FX_NAM_DEV.ldr` для DEV_BOARD и `Pangaea_CP100FX_NAM_MONO.ldr` для MONO. Образ выдаётся один раз при старте MCU. После READY идут INFO и запись MASTER.PARAMS без чтения. Холодный старт 127/127. При замене DXE в CCES STM32 восстанавливает последние уровни и mute. Пресеты и передача модели отложены.

По PN_EB_V1A и PN_FX_V2B_Mod01 исправлены SRU2 и контроль CS. DPI 1/2/3/5 соответствуют MOSI/MISO/SCK/CS. Хостовые тесты маршрутов, запуска, обеих сторон SPI и кодека прошли. Сборка CCES, проверка MAP, загрузки LDR с питания, SPIA DMA, CS, MISO, звука, ресурса ISR и перезапуска только DSP на плате остаются открытыми.

## Next

Qualify SPI N2P1 activation and dry fallback on hardware. Recheck MAP and measured full handler after changes. Preserve safe codec READY cold-start and separately qualify production SDRAM. A2-Lite and further optimization later; no need to reopen closed experiments.

Historical simulator logs, retired static estimates and early bring-up evidence: [pre-cleanup tree](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/tree/2cb873db506e95479b39e370740369cdf639d23b), [earlier harness](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/tree/b01bc07e191fd6696a3228c5e411615795f15c47).

## Legacy FX migration

Owner goal: sonic recreation and justified improvements, not bit-exact parity. [Integration](docs/legacy-fx-integration.md) based on framework; [legacy ISR routing](docs/legacy-audio-isr.md). Gate and compact PRE/POST opt-in target candidates, extended FX graph host-only until memory/CCES/real-time qualification. Default/NAM/STM32 unchanged. All new effect control snapshots prepared in foreground, type/large state changes only after OFF acknowledgement; do not activate unqualified extended graph on target. Preset ABI, tails/admission, target FIR and listening remain open. Old research source/evidence pinned at `a3fd07bc668996d52eee7be0fbe5ac38550f416f`.

## Legacy FX migration milestone verified

Host qualification of code commit `ff3fdf0` completed: [run 51943977051](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/actions/runs/51943977051), all four profiles (default, gate, gate+slots, extended) PASS in normal and ASan/UBSan builds, existing NAM lifecycle regressions PASS. Full 65536-index compact LFO comparison max absolute bipolar error 4.76837158e-6; all seven RV modes produce nonzero wet impulse returns. This does not certify target timing, combined A2 resource admission, SDRAM or subjective sound matching. First next target milestone: CCES default/gate/slots builds, MAP and hardware smoke test; then FIR accelerator/SDRAM spatial target integration and live preset/tail/control semantics.
Research branch closure: `83708c7` (`legacy-firmware-analysis`). Old source remains available only as reference; no merge into dev or framework branch performed.

## Nominal DSP timing and spatial transitions

Owner: all sound algorithm design calculations nominal 48000 Hz / 24000 Hz; DEV_BOARD actual 48828.125 Hz intentionally stricter deadline, direct DSP cycle/performance telemetry remains actual. Delay Time only fixed-head crossfade; no swept read position. Live spatial host implementation: tail drain, 20ms time crossfade, smooth controls, two-bank structural transition; at most two states, target allocation/admission still open. See docs/legacy-fx-integration.md. Preset transaction next.

## Atomic preset parameter transactions

Internal bounded batch API cp100fx_dsp_preset_submit, foreground validation/preparation, single READY publication, start-of-complete-block commit, end-of-block applied acknowledgement. No partial publications on failed preparation; affected fault before commit rejects and foreground cancels. Loaded NAM/IR resources only; active PRE/POST/PA type replacement currently requires OFF, spatial bank admission required. Full preset resource loader/STM32 protocol not yet implemented. [Contract](docs/dsp-preset-transaction.md).

Host resource extension: staged inactive Cabinet IR token commits at the same preset block boundary, shared input history and 128-frame FIR-output crossfade; live PRE/POST type selection via inactive state bank in extended host only. Old bank ownership enforced until fade ends. Compact target OFF-only and single-state unchanged. NAM model replacement and target FIRA admission remain open. See docs/dsp-preset-transaction.md.

Target preparation: packed RV default geometry + union with common network reduces large float rings per bank 752720→241664 words, two banks ~1.84 MiB. No automatic 120s cutoff: natural tails retained until quiet or explicit Tails Off, including high feedback. [Target admission](docs/fx-target-admission.md); CCES/MAP, SDRAM hot access, FIRA/IIRA and actual target timing remain unqualified.

## Latest verified host milestone

Host qualification of `3b2ce7a`: [run 51948473624](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/actions/runs/51948473624), job 160614748939, all four profiles PASS normally and under ASan/UBSan; existing NAM lifecycle tests PASS. Packed Reverb validates all128 sizes, max223948 packed words, 969164-byte host legacy_rv_port; 5 geometries x40000 ticks x2 outputs (400000 exact dense-oracle comparisons per build), matching final state cursors/history. All seven RV modes nonzero wet impulses. Delay fixed-head crossfade/queued time, Delay and RV tails after bypass, re-enable with history, retiring-bank release, atomic READY/reject/commit, inactive IR token and active host slot transitions verified. No target build, measured cycles, FIRA/IIRA, full NAM/IR preset transport or listening qualification. All sound calculations remain nominal 48/24 kHz, actual hardware telemetry unchanged.
