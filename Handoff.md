# HANDOFF — CP100FX SHARC

Рабочая база dev, текущий этап: независимая библиотека в dev; framework разрабатывается отдельно. [SHARC repo](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC) и [STM32 dev](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/tree/dev). Правила [AGENTS.md](AGENTS.md), план [ROADMAP.md](ROADMAP.md), [индекс](docs/README.md).

## Подтверждённый результат

DEV_BOARD PN_EB_V1A, ADSP-21489 -4B, 400 MHz, CLKIN 25 MHz, fs 48828.125 Hz, 32 frames, 262144 cycles/block. MCLK DAI_P08, BICK P06, LRCK P09, ADC SDTO P10 → SPORT3 RX DMA, SPORT0 TX → P20 DAC, XP2-43 ↔ XP2-30. STM32 I2S3 slave. Standalone JTAG, active-low persistent READY DAI_P07 → PC15, codec PDN PB8 held low until READY; see [protocol](docs/sharc-dsp.md). Production MONO/STEREO retain legacy boot/runtime SPI.

- [Baked A2-Full](docs/nam/audio-isr.md) Peavey 5150 Full N2P1 E9506891: owner good audio, status 2, 1125746 blocks after warm restart (~737.77 s of nominal audio), all measured deadline/DMA/MODE1/clip counters zero. Worst observed near-return body across both runs 230444 cycles/block (7201.38/sample), 31700 spare (12.09%); to retain 10% reserve allow ≤5485 additional measured cycles less dispatcher overhead. First single anomaly did not recur; cause unknown. Not vector-to-RTI WCET.
- [MAP verified](docs/nam/production-memory.md): code+ABI 538 NW, scratch 198, MODEL 696, ABI 51, DMA 400 words, pools 32768 each reserved, baked+workspace 25428/31232 words, 5804 free. Removing fixture leaves calculated 18443 words in Block 2 rest. No external allocation; stack/heap LDF lengths 7852/8190, actual usage unmeasured.
- [Trained parity/ABI](docs/nam/trained-abi.md): isolated trained v3 on bbee023, 672 blocks, max folded 227805 cycles, max error vs baseline 6.14673e-8, no MODE1 failures; scheduled bit-identical. Folded only in normal build, baseline/scheduled comparison-only.
- [SDRAM](docs/nam/production-memory.md): standalone destructive 12789-word MS0 test passed; 100 MHz SDCLK measured at R5. Production timing/part qualification and cold paired startup not closed. Warm restart result uses internal SRAM only.

## Build and ownership

CCES 2.12.1, Debug/Release internal staging, SDRAM standalone external staging. Checked-in test defines off; ordinary audio gain-only until production transport/activation. For listening set CP100FX_NAM_AUDIO_TEST=1 in Release C and generate ignored fixture with prepare_audio.py. Comparative flags separate. Permanent audio_perf always on. One audio ISR, control polling; load/reset/prewarm before inference, no concurrent mutation. Snapshot/reset API for future STM32 telemetry. No STM32 protocol change yet.

## Next

Coordinate model transfer, validate complete canonical N2P1 before touching hot pools; quiesce inference for load/reset/activation and handle failure/bypass. Recheck MAP and measured full handler after changes. Preserve safe codec READY cold-start and separately qualify production SDRAM. A2-Lite and further optimization later; no need to reopen closed experiments.

Historical simulator logs, retired static estimates and early bring-up evidence: [pre-cleanup tree](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/tree/2cb873db506e95479b39e370740369cdf639d23b), [earlier harness](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/tree/b01bc07e191fd6696a3228c5e411615795f15c47).

## Independent DSP effects and legacy research

- Библиотека [effect-library](sharc-cces/effect-library/README.md) находится в dev после squash merge `09b2548`: 17 независимых модулей с caller-owned state, отдельными API и host-тестами. Общие pure helpers и read-only constants допустимы. Никаких изменений Audio ISR, firmware source roots, NAM, SPI, slots или preset manager.
- [CI dev run 51956459558](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/actions/runs/51956459558) на `d261f4d` завершился SUCCESS. Исторический source-branch CI также подтвердил 17 независимых сборок, instance isolation, exact block partition invariance, bypass, специальные регрессии, ASan/UBSan и отсутствие изменяемых static data. CCES, target memory/timing, FIRA/IIRA и listening ещё не квалифицированы.
- [Результаты исследования MONO](docs/legacy_firmware/README.md) и [актуальные решения](docs/legacy_firmware/library-decisions.md) сохранены в dev. Исследование закрыто для реконструкции характера звучания, не bit parity. Старый исследовательский код и тесты не переносились. По решению владельца обе лишние ветки подлежат удалению без архивного тега; фактическое удаление проверяется отдельно. Не использовать их историю как рабочую базу.
- Framework `feature/dsp-module-framework` и связанная STM32 SPI разработка остаются отдельными. Совместимость API и интеграцию DSP-модулей отложить до явного указания владельца. [Design notes](docs/design/README.md) — неутверждённые исторические идеи, не спецификация.

