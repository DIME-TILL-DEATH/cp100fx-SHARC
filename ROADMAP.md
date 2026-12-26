# CP100FX — Roadmap

## Завершено

- DEV_BOARD SPORT3 RX / SPORT0 TX, PCG, AK4621, READY и базовый звук.
- A2-Full folded: [trained parity и ABI](docs/nam/trained-abi.md), [реальный аудиотест и длительный warm restart](docs/nam/audio-isr.md), [Release MAP](docs/nam/production-memory.md).
- Постоянный измеритель Audio ISR, snapshot/reset из polling. Worst observed 230444/262144 cycles/block (87.91%); 31700 абсолютный измеренный остаток, 5485 при 10% reserve до учёта dispatcher. Не WCET.
- Standalone SDRAM workspace qualification, не production qualification.
- На основе эффектов оригинальной MONO прошивки создана [независимая библиотека DSP-эффектов](sharc-cces/effect-library/README.md): 17 модулей. Библиотека интегрирована в репозиторий (dev), но не в проект CCES, Audio ISR или DSP Framework. Дальнейшая разработка эффектов ведётся на её основе. [Результаты исследования](docs/legacy_firmware/README.md) сохранены в dev.

## Направление: STM32 → SHARC модели

1. Согласовать framing, word order, CRC, size, ошибки и flow control в обоих репозиториях. Не переиспользовать IR/preset packets без спецификации.
2. Передавать canonical N2P1 во staging; полная проверка до записи горячих данных. Один active model, запрет concurrent mutation. Безопасное выключение inference, load/reset/prewarm вне активного ISR, публикация активации на границе блока, bypass/failure handling.
3. Подключить управление DSP и телеметрию загрузки из foreground, не увеличивать SPI работу в ISR.
4. Повторить MAP/target timing при изменении тракта, прогон реального audio/DMA, проверить cold/warm READY и модель после передачи. Квалифицировать production SDRAM только при необходимости и после проверки D4.
5. Оптимизировать Full при необходимости (ориентир 7000 cycles/sample для kernel), развивать A2-Lite 3ch отдельным schedule, затем A1 и другие модули. Не реанимировать закрытые ring-SIMD, x2 и microkernel эксперименты.

Фиксированные ограничения: 400 MHz DEV_BOARD, fs 48828.125 Hz, 32 stereo frames, one audio ISR + polling, горячие данные только SRAM. Серийная частота 48 kHz; не переносить hardware timing между платами.

## Независимая библиотека DSP-эффектов

База дальнейшей разработки — уже существующая библиотека из раздела «Завершено», восстановленная на основе эффектов оригинальной MONO прошивки для сохранения характера звучания. [Host CI в dev](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/actions/runs/51956459558) — SUCCESS; целевая квалификация ещё не выполнена. Не создавать альтернативную библиотеку и не возвращаться к исследовательскому коду.

До явного решения владельца об интеграции:
- Поддерживать независимые модули, caller-owned state, host-тесты и документацию; не подключать их к Audio ISR, DSP Framework, SPI и preset manager.
- Framework и связанное STM32 управление развивать отдельно; не фиксировать API библиотеки под ещё меняющийся framework.

После согласования интеграции:
- Определить контракт API и размещение состояния, квалифицировать CCES, SRAM/SDRAM, worst-case target timing и FIRA/IIRA.
- Проверить характер звучания на реальном устройстве, затем интегрировать согласованные модули и квалифицировать весь тракт.
- Отдельно спроектировать и проверить полный preset resource transaction и распределение SDRAM.

См. [техническое исследование](docs/legacy_firmware/README.md), [актуальные решения](docs/legacy_firmware/library-decisions.md), [неутверждённые design notes](docs/design/README.md). Не возобновлять отвергнутую интеграцию.
