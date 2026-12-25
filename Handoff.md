# HANDOFF — CP100FX SHARC

> [Audio ISR / baked NAM](docs/nam/audio-isr.md): feature/nam-audio-isr from dev e4edee4. Release bench opt-in baked Peavey 5150 Full (local ignored fixture, CRC E9506891), mono selected ADC to dual mono DAC. Folded loader, prewarm before DMA; permanent C-handler instrumentation and coherent foreground snapshot/reset. Owner confirmed audible NAM and long warm-restart run (same executable as ac38b38): status=2, CRC E9506891, 1125746 blocks (737.77 s of nominal audio), all measured deadline, DMA, MODE1 and clip counters zero. Near-return handler max 230414/262144 cycles (87.90%, 31730 spare); retain 230444 as worst observed across both runs. First run's single DMA/late-entry anomaly did not recur; cause unknown. Standalone audio stability check passed, current MAP inspection pending. Normal configs without test flag remain gain-only; no STM32 protocol change.

> Folded is the sole normal-build A2-Full path; nam_pipeline_load() prepares it automatically, then caller resets before processing. Baseline/scheduled are comparative-profile only. Baked standalone audio dispatch now implemented on feature/nam-audio-isr; production model transport pending. Keep one nonnested audio ISR, polling elsewhere; noncritical LED timer may be delayed/dropped. See [policy](docs/nam/trained-abi.md#accepted-integration-policy-and-merge-boundary).

> [Trained A2-Full / IRQ ABI](docs/nam/trained-abi.md): owner confirmed isolated target PASS v3 at bbee023 (672 blocks, CRC D21B657F, folded max 227805 cycles, error vs baseline 6.14673e-8, no MODE1 failures). Folded selected for normal builds; baseline/scheduled profile-only. Test flags removed. Practical ISR/deadline validation passed for standalone baked Release; production transport and current MAP remain pending.
> [Профиль 400 МГц](docs/nam/profile-400.md). Владелец подтвердил на DEV_BOARD профиль v2 (37a7268), status 5, 120 блоков. Максимумы baseline / scheduled / folded составили 260894 / 233761 / 227805 тактов на блок. Выходы на синтетике совпали побитно. У folded осталось 13,10% до DMA. На хосте пиковая ошибка folded относительно baseline на публичной A2.nam составила 1,19 × 10⁻⁷. Обученная модель на плате проверена (v3); дальше IRQ/ABI и полный аудиотракт с folded. Эксперимент x2 закрыт. Release по умолчанию запускает аудио без NAM. Для теста задать CP100FX_NAM_PROFILE=1 в C и ASM.

> **Этап 1.** В основную сборку добавлены размещение A2-Full и конфигурация SDRAM. [Карта и проверка](docs/nam/production-memory.md). Сборки Debug, Release и SDRAM подтверждены владельцем. Обе MAP проверены. Инициализация SDRAM и тест 12789 слов на DEV_BOARD подтверждены. Повторный READY и SDCLK 100 МГц подтверждены. Открыты проверка DXE и [отложенная проверка холодного старта AK4621 через READY](docs/sharc-dsp.md). Изолированный результат ниже относится к предыдущему этапу.

## Репозитории и правила

[cp100fx-SHARC](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC), kernel milestone branch `feature/nam-a2-full-streaming`, [PR #5](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/pull/5), integration base dev. [STM32 pangaea_cp100fx](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx). Shared protocol changes coordinated in both repos. [AGENTS.md](AGENTS.md), [ROADMAP.md](ROADMAP.md), [docs](docs/README.md). Owner runs CCES/target; do not claim new validation or repeat tests without touched code/concrete fault.

## Аппаратная база

DEV_BOARD PN_EB_V1A audio confirmed at Audio_poth_work and after an MCU reset in SDRAM. CLKIN 25 MHz; MCLK DAI_P08, BICK DAI_P06, LRCK DAI_P09; ADC SDTO DAI_P10 → SPORT3 RX/DMA, SPORT0 TX/DMA → DAI_P20 DAC SDTI; jumper XP2-43 ↔ XP2-30. Standalone master/expression gain, not bit-exact bypass. MONO/STEREO retain legacy mapping and STM32-controlled boot. [Pinout](docs/board-pinout.md), [protocol](docs/sharc-dsp.md). Keep SPORT/DMA, audio routes and 32-frame block.

## Предыдущий результат в симуляторе при бюджете 450 МГц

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

Debug/Release/SDRAM link `sharc-cces/source/nam/pipeline/` via `sharc-cces/cp100fx.ldf`. Debug/Release use internal staging. SDRAM is an explicit standalone JTAG configuration with MS0 qualification. Standalone baked NAM audio dispatch implemented and owner-tested; dynamic model transport remains pending. Base dev Release starts gain-only; the current bench branch enables the local listening fixture in Release. Only the opt-in NAM profile stops before DMA. The original C reference, N2 loader and scalar code are host-only. ABI masks interrupts.

Host checks passed with `make -C sharc-cces/tests/nam test` and `make -C sharc-cces/tests/nam sanitize-ubsan` (5 C programs, 21 Python tests, emulated registers and memory). The audio and protocol host tests also passed. No CCES toolchain or production MAP in this workspace.

Removed isolated projects/harnesses, fixture generator, runner, failed ring-SIMD and dependent microkernel/streaming-layer experiments. All original evidence and sources in [pinned pre-cleanup history](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/tree/b01bc07e191fd6696a3228c5e411615795f15c47). Cleanup is not a new target build or run.

## Следующие задачи

1. [Application memory layout](docs/nam/production-memory.md) implemented in source. Owner confirmed Debug build on `0b77312`. Fixed SDRAM cc0020 (undefined `pSDSTAT0`) using ADSP-21489 IOP 0x1803. Owner reported Release and SDRAM builds without errors or warnings. Both XML maps passed symbol checks. SDRAM moves 12789 words out of Block 2, leaving 31232 words in mem_block2_pm32_rest. Direct DXE checks and board qualification pending. DEV_BOARD and STEREO schematics agree on MS0. DEV_BOARD initially returned BUSY (5) before SDRAM setup. D2 confirmed -4B (400 MHz). Check D4 timing grade. Confirmed EPCTL=0xF1 (B0SD set), SDSTAT0=8 on entry. SDCTL/SDRRC preset observed before ___lib_setup_c. Standalone SDRAM now handles the exact DEV_BOARD preset destructively. Owner confirmed first READY (2) on 29ea80e with all 12789 words passing. Repeat READY and 100 MHz SDCLK on R5 confirmed. Resetting STM32 after SHARC started restored audio. Verify [active-low audio READY](docs/sharc-dsp.md) with the matching STM32 dev firmware in both startup orders and after a DXE reload. Keep 7000 cycles/sample as a further optimization target. Measure the integrated audio callback with IRQ/DMA to determine the actual control budget.
2. Use the accepted single audio-ISR ownership: keep the current kernel IRQ mask, scalar primary-register C entry and non-reentrant bridge. Other control tasks poll; optional LED timer may be deferred/dropped. Practical ISR context and measured deadline passed in standalone baked Release; repeat when integration changes timing or ownership. No exhaustive nested IRQ work required.
3. Coordinate STM32 transport and word order; validate host topology and complete target image before writing hot memory. Load/reset/activate outside callback, no concurrent mutation; safe bypass/failure handling.
4. Inspect current integrated Release MAP; standalone measured audio-handler deadline and long-run DMA indicators passed on DEV_BOARD. Preserve telemetry and remeasure after production transport/activation or other module changes. Per-sample parity was confirmed in isolated trained v3, not independently measured in this audible run.
