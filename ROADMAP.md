# CP100FX — Roadmap

## Завершено

- DEV_BOARD SPORT3 RX / SPORT0 TX, PCG, AK4621, READY и базовый звук.
- A2-Full folded: [trained parity и ABI](docs/nam/trained-abi.md), [реальный аудиотест и длительный warm restart](docs/nam/audio-isr.md), [Release MAP](docs/nam/production-memory.md).
- Постоянный измеритель Audio ISR, snapshot/reset из polling. Worst observed 230444/262144 cycles/block (87.91%); 31700 абсолютный измеренный остаток, 5485 при 10% reserve до учёта dispatcher. Не WCET.
- Standalone SDRAM workspace qualification, не production qualification.

## Текущий этап: DSP module framework

- [Статическая цепочка, интерфейс модулей и NAM lifecycle](docs/dsp-module-framework.md): реализовано, focused host tests GCC/UBSan PASS, требуется target acceptance (обычная и baked сборки, переключение, MAP, ISR budget). Без динамического графа.

## Следующий этап управления STM32 ↔ SHARC

- [Связанные исходники SPI v1](docs/spi-control-v1.md) проверены на хосте с очередью STM32, типизированными записями MASTER и отдельной телеметрией. Проверить в CCES и на стенде обе платы, включая повторную загрузку и восстановление пары.
- До подключения остальных модулей провести аудит ID (SYS=0, MASTER=1, NAM=2), типов, диапазонов и включения в общем снимке модуля.

1. [Запуск и перезапуск](docs/sharc-dsp.md) и [SPI](docs/spi-control-v1.md) реализованы для DEV_BOARD и MONO. Сформировать `Pangaea_CP100FX_NAM_DEV.ldr` и `Pangaea_CP100FX_NAM_MONO.ldr` в режиме SPI Master Boot. На стенде проверить холодный старт без CCES, смену владельца SPI, первые INFO и MASTER без чтения, DXE через CCES при работающей STM32, прерывание кадра, MAP и ISR. Пресеты и IR отложены.
2. [Загрузка N2P1 и смена профиля](docs/control-architecture.md) реализованы, проверены на хосте с имитацией ядра. На стенде проверить два реальных профиля, ошибку до ACTIVATE, переход через сухой сигнал и MASTER во время передачи. Затем при необходимости сравнить N2P1, N2 и порядок SIMD без адресов по времени до звука и SRAM.
3. В [контракте управления](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/feature/dsp-spi-control/docs/control-architecture.md) разделены адреса SPI и внутренние ID цепочки. До расширения control_write зафиксировать отображение и типы значений. При добавлении модулей подключать соответствующие сечения PREAMP, AMP, CAB1 и CAB2. Сохранить SPI в основном цикле.
4. Повторить MAP/target timing при изменении тракта, прогон реального audio/DMA, проверить cold/warm READY и модель после передачи. Квалифицировать production SDRAM только при необходимости и после проверки D4.
5. Оптимизировать Full при необходимости (ориентир 7000 cycles/sample для kernel), развивать A2-Lite 3ch отдельным schedule, затем A1 и другие модули. Не реанимировать закрытые ring-SIMD, x2 и microkernel эксперименты.

Фиксированные ограничения: 400 MHz DEV_BOARD, fs 48828.125 Hz, 32 stereo frames, one audio ISR + polling, горячие данные только SRAM. Серийная частота 48 kHz; не переносить hardware timing между платами.

## Дальнейшие задачи

- Тюнер и USB. Сохранить основную частоту аудио, проверить отдельный поток чистого входа, фильтрацию и децимацию.
- Delay. Предусмотреть единый TIME_MS u16 LE, согласовать пределы, применение на границе блока и хранение хвоста. Синхронизацию Tap Tempo проектировать вместе со STM32.

## Legacy FX migration

Owner goal: sonic recreation and justified improvements, not bit-exact parity. [Integration](docs/legacy-fx-integration.md) based on framework; [legacy ISR routing](docs/legacy-audio-isr.md). Gate and compact PRE/POST opt-in target candidates, extended FX graph host-only until memory/CCES/real-time qualification. Default/NAM/STM32 unchanged. All new effect control snapshots prepared in foreground, type/large state changes only after OFF acknowledgement; do not activate unqualified extended graph on target. Preset ABI, tails/admission, target FIR and listening remain open. Old research source/evidence pinned at `a3fd07bc668996d52eee7be0fbe5ac38550f416f`.

## Legacy DSP integration status

Host qualification of code commit `ff3fdf0` completed: [run 51943977051](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/actions/runs/51943977051), all four profiles (default, gate, gate+slots, extended) PASS in normal and ASan/UBSan builds, existing NAM lifecycle regressions PASS. Full 65536-index compact LFO comparison max absolute bipolar error 4.76837158e-6; all seven RV modes produce nonzero wet impulse returns. This does not certify target timing, combined A2 resource admission, SDRAM or subjective sound matching. First next target milestone: CCES default/gate/slots builds, MAP and hardware smoke test; then FIR accelerator/SDRAM spatial target integration and live preset/tail/control semantics.

## Nominal DSP timing and spatial transitions

Owner: all sound algorithm design calculations nominal 48000 Hz / 24000 Hz; DEV_BOARD actual 48828.125 Hz intentionally stricter deadline, direct DSP cycle/performance telemetry remains actual. Delay Time only fixed-head crossfade; no swept read position. Live spatial host implementation: tail drain, 20ms time crossfade, smooth controls, two-bank structural transition; at most two states, target allocation/admission still open. See docs/legacy-fx-integration.md. Preset transaction next.

## Atomic preset parameter transactions

Internal bounded batch API cp100fx_dsp_preset_submit, foreground validation/preparation, single READY publication, start-of-complete-block commit, end-of-block applied acknowledgement. No partial publications on failed preparation; affected fault before commit rejects and foreground cancels. Loaded NAM/IR resources only; active PRE/POST/PA type replacement currently requires OFF, spatial bank admission required. Full preset resource loader/STM32 protocol not yet implemented. [Contract](docs/dsp-preset-transaction.md).

Host resource extension: staged inactive Cabinet IR token commits at the same preset block boundary, shared input history and 128-frame FIR-output crossfade; live PRE/POST type selection via inactive state bank in extended host only. Old bank ownership enforced until fade ends. Compact target OFF-only and single-state unchanged. NAM model replacement and target FIRA admission remain open. See docs/dsp-preset-transaction.md.

Target preparation: packed RV default geometry + union with common network reduces large float rings per bank 752720→241664 words, two banks ~1.84 MiB. No automatic 120s cutoff: natural tails retained until quiet or explicit Tails Off, including high feedback. [Target admission](docs/fx-target-admission.md); CCES/MAP, SDRAM hot access, FIRA/IIRA and actual target timing remain unqualified.

## Latest verified host milestone

Host qualification of `3b2ce7a`: [run 51948473624](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/actions/runs/51948473624), job 160614748939, all four profiles PASS normally and under ASan/UBSan; existing NAM lifecycle tests PASS. Packed Reverb validates all128 sizes, max223948 packed words, 969164-byte host legacy_rv_port; 5 geometries x40000 ticks x2 outputs (400000 exact dense-oracle comparisons per build), matching final state cursors/history. All seven RV modes nonzero wet impulses. Delay fixed-head crossfade/queued time, Delay and RV tails after bypass, re-enable with history, retiring-bank release, atomic READY/reject/commit, inactive IR token and active host slot transitions verified. No target build, measured cycles, FIRA/IIRA, full NAM/IR preset transport or listening qualification. All sound calculations remain nominal 48/24 kHz, actual hardware telemetry unchanged.
