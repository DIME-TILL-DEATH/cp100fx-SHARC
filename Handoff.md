# HANDOFF — CP100FX SHARC

Рабочая база dev, текущий этап feature/dsp-module-framework. [SHARC repo](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC) и [STM32 dev](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/tree/dev). Правила [AGENTS.md](AGENTS.md), план [ROADMAP.md](ROADMAP.md), [индекс](docs/README.md).

## Парное управление STM32

В [SPI v1](docs/spi-control-v1.md) именованы поля LOAD, FAULTS, индикаторов и MASTER. На линии прежние кадры. Обработчики SYS и MASTER разделены. Внутренний ID NAM теперь 2, одноимённый адрес на линии зарезервирован. Формат модели без изменений. Парные хостовые тесты с STM32 `feature/dsp-spi-control` проходят от setter и очереди до SHARC. Следующая проверка — CCES и платы. Ниже приведены результаты предшествующих аппаратных испытаний.

## Подтверждённый результат

DEV_BOARD PN_EB_V1A, ADSP-21489 -4B, 400 MHz, CLKIN 25 MHz, fs 48828.125 Hz, 32 frames, 262144 cycles/block. MCLK DAI_P08, BICK P06, LRCK P09, ADC SDTO P10 → SPORT3 RX DMA, SPORT0 TX → P20 DAC, XP2-43 ↔ XP2-30. STM32 I2S3 slave. Standalone JTAG, active-low persistent READY DAI_P07 → PC15, codec PDN PB8 held low until READY; see [protocol](docs/sharc-dsp.md). Production MONO/STEREO retain legacy boot/runtime SPI.

- [Baked A2-Full](docs/nam/audio-isr.md) Peavey 5150 Full N2P1 E9506891: owner good audio, status 2, 1125746 blocks after warm restart (~737.77 s of nominal audio), all measured deadline/DMA/MODE1/clip counters zero. Worst observed near-return body across both runs 230444 cycles/block (7201.38/sample), 31700 spare (12.09%); to retain 10% reserve allow ≤5485 additional measured cycles less dispatcher overhead. First single anomaly did not recur; cause unknown. Not vector-to-RTI WCET.
- [MAP verified](docs/nam/production-memory.md): code+ABI 538 NW, scratch 198, MODEL 696, ABI 51, DMA 400 words, pools 32768 each reserved, baked+workspace 25428/31232 words, 5804 free. Removing fixture leaves calculated 18443 words in Block 2 rest. No external allocation; stack/heap LDF lengths 7852/8190, actual usage unmeasured.
- [Trained parity/ABI](docs/nam/trained-abi.md): isolated trained v3 on bbee023, 672 blocks, max folded 227805 cycles, max error vs baseline 6.14673e-8, no MODE1 failures; scheduled bit-identical. Folded only in normal build, baseline/scheduled comparison-only.
- [SDRAM](docs/nam/production-memory.md): standalone destructive 12789-word MS0 test passed; 100 MHz SDCLK measured at R5. Production timing/part qualification and cold paired startup not closed. Warm restart result uses internal SRAM only.

## Build and ownership

CCES 2.12.1, Debug/Release internal staging, SDRAM test with external staging. Checked-in test defines off; ordinary audio gain-only until production transport/activation. For listening set CP100FX_NAM_AUDIO_TEST=1 in Release C and generate ignored fixture with prepare_audio.py. Comparative flags separate. Permanent audio_perf always on. One audio ISR, control polling; load/reset/prewarm before inference, no concurrent mutation. The paired build exposes coherent performance snapshots to STM32.

## Current branch: DSP module framework

Static stereo float32 chain and NAM module implemented in source; [contract and tests](docs/dsp-module-framework.md). Baked startup preserved; hard enable/disable at block boundaries, 4-block ramp and 224 live-input warm blocks on re-enable, no runtime foreground raw call. Default no-model stays integer gain-only. Focused host lifecycle tests (with/without model, GCC and UBSan) passed; new CCES build/MAP/target acceptance pending; prior audio numbers remain historical.

## Холодный старт и отладка

[Последовательность](docs/sharc-dsp.md) согласована с STM32 `feature/dsp-spi-control` для DEV_BOARD и MONO. Владелец добавляет в STM32 `Pangaea_CP100FX_NAM_DEV.ldr` для DEV_BOARD и `Pangaea_CP100FX_NAM_MONO.ldr` для MONO. Образ выдаётся один раз при старте MCU. После READY идут INFO и запись MASTER.PARAMS без чтения. Холодный старт 127/127. При замене DXE в CCES STM32 восстанавливает последние уровни и mute. Пресеты и передача модели отложены.

По PN_EB_V1A и PN_FX_V2B_Mod01 исправлены SRU2 и контроль CS. DPI 1/2/3/5 соответствуют MOSI/MISO/SCK/CS. Хостовые тесты маршрутов, запуска, обеих сторон SPI и кодека прошли. Сборка CCES, проверка MAP, загрузки LDR с питания, SPIA DMA, CS, MISO, звука, ресурса ISR и перезапуска только DSP на плате остаются открытыми.

## Next

Select the transfer layout and validate the complete image before touching hot pools; quiesce inference for load/reset/activation and handle failure/bypass. Recheck MAP and measured full handler after changes. Preserve safe codec READY cold-start and separately qualify production SDRAM. A2-Lite and further optimization later; no need to reopen closed experiments.

Historical simulator logs, retired static estimates and early bring-up evidence: [pre-cleanup tree](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/tree/2cb873db506e95479b39e370740369cdf639d23b), [earlier harness](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/tree/b01bc07e191fd6696a3228c5e411615795f15c47).
