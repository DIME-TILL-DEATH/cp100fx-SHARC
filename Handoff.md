# HANDOFF — CP100FX SHARC

Краткий постоянный контекст проекта. Правила разработки и навигация: [docs/AGENTS.md](docs/AGENTS.md). Архитектура и аппаратная база: [docs/](docs/README.md).

**Репозиторий:** [cp100fx-SHARC](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC)  
**Связанный репозиторий:** [pangaea_cp100fx](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx)  
**Основная интеграционная ветка:** `dev`  
**База NAM:** `feature/nam-a2`  
**Текущая рабочая ветка исправлений:** `fix/nam-a2-sharc-abi`

## Назначение и архитектура

- STM32F405 управляет устройством, UI, настройками и периферией.
- ADSP-21489 выполняет цифровую обработку аудио.
- AK4621 — стерео ADC/DAC.
- SHARC принимает ADC stream через SPORT3 RX/DMA, обрабатывает блоки и передаёт через SPORT0 TX/DMA в DAC.
- SRU связывает SPORT/PCG и физические DAI pins; DMA переносит слова между SPORT и памятью.
- Базовый аудиотракт проверен владельцем: сигнал слышен на выходе наушников. Текущая standalone-обработка использует master/expression gain; это не bit-exact bypass.

## Постоянная аппаратная база DEV_BOARD PN_EB_V1A

- SHARC: ADSP-21489, CLKIN 25 MHz.
- Codec: AK4621.
- SHARC clocks: MCLK DAI_P08, BICK DAI_P06, LRCK DAI_P09.
- Audio data: ADC SDTO → DAI_P10 → SPORT3 RX; SPORT0 TX → DAI_P20 → DAC SDTI.
- Для MCLK требуется перемычка XP2 pin 43 (DAI_P08) ↔ XP2 pin 30 (MCLKI).
- DEV_BOARD pin map: [docs/board-pinout.md](docs/board-pinout.md).

## NAM implementation direction

- Все NAM исходники для SHARC находятся в `sharc-cces/source/nam/`; тесты — в `sharc-cces/tests/nam/`, постоянная документация — в `docs/nam/`.
- Host converter разбирает NAM JSON и создаёт N2 v1 binary; SHARC JSON не разбирает. Формат: 40-byte header (10 × 32-bit words), CRC32, float32 payload в Core weight order; спецификация — [docs/nam/a2-binary-format-v1.md](docs/nam/a2-binary-format-v1.md).
- Host converter поддерживает standalone WaveNet и SlimmableContainer с обязательным `--variant lite|full`; target N2 loader использует uint32_t word API, совместимый с 32-bit addressable SHARC words. CCES build после этого изменения ещё не проверен.
- A2 reference прошёл локальное numerical comparison с generic NeuralAmpModelerCore 0.7.0 для Lite/Full и реальных извлечённых submodels; подробности в локальном отчёте владельца.
- A2-Full reference получил segmented-history API: 23 layer rings + отдельный head ring. Это снимает требование к одному 50,960-word объекту, но итоговое размещение всего состояния в LDF ещё не проверено.
- Одна активная модель и весь рабочий набор размещаются во внутренней памяти ADSP-21489. SDRAM и multi-preset management отложены.
- Приоритет — максимально быстрая inference реализация: общий A2 reference → converter → A2-Full two-PE/SIMD → A2-Lite → A1.
- Независимый A2 reference поддерживает 3- и 8-канальные конфигурации; первым оптимизируется A2-Full (8 каналов). Код hx-stomp-nam не копируется.
- Собственные SHARC kernels используют идеи SIMD, pairwise weight layout и memory scheduling из [nocaseguy/hx-stomp-nam](https://github.com/nocaseguy/hx-stomp-nam); автор и проект указываются в NAM documentation.
- NAM вызывается из существующего audio block callback; SPORT/DMA/SRU architecture не меняется.
- Подробности и критерии: [docs/nam-sharc-porting.md](docs/nam-sharc-porting.md).

## Текущая NAM готовность

- Portable A2 reference (3/8 channels) numerically cross-checked against pinned Core generic WaveNet; local report: zero harness failures, block-size invariance and reset parity.
- Host converter/loader baseline tests passed on Windows before current fixes. Current word-oriented loader, segmented-history API, SlimmableContainer CLI support and expanded tests require rerun.
- Current target ABI fixes and complete Debug/Release CCES build are pending local verification. Full state placement across internal memory sections is not yet proven.
- Optimized A2-Full SIMD/two-PE kernel, shared SPI model transfer and audio callback integration are not implemented.

## Производительность

CCES Cycle Accurate Simulator используется для ранней оценки; итоговые cycles/sample и worst-case block cycles измеряются на ADSP-21489 через EMUCLK. Не использовать single-step, breakpoints или printf в измеряемом участке. Текущий DMA block = 32 frames; 64 frames — отдельный latency/performance эксперимент.

Опубликованные hx-stomp-nam cycle measurements — ориентир для постановки целей, не гарантия на ADSP-21489. Любой результат подтверждается на нашей плате: worst-case cycles/sample, block time, SRAM footprint и запас до audio deadline. Внутренняя память — единственная память активной модели на первом этапе.

## Текущая задача

Работа над NAM inference kernels и их производительностью. Текущий fix branch: `fix/nam-a2-sharc-abi` (от `feature/nam-a2`). Аппаратный bring-up завершён для базового проходного тракта; не возвращаться к тестированию железа без конкретной причины.

## Репозитории

- SHARC: https://github.com/DIME-TILL-DEATH/cp100fx-SHARC
- STM32: https://github.com/DIME-TILL-DEATH/pangaea_cp100fx
- NAM Core: https://github.com/sdatkinson/NeuralAmpModelerCore
- SHARC NAM reference: https://github.com/nocaseguy/hx-stomp-nam
