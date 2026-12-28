# CP100FX — Roadmap

## Завершено

- DEV_BOARD SPORT3 RX / SPORT0 TX, PCG, AK4621, READY и базовый звук.
- A2-Full folded: [trained parity и ABI](docs/nam/trained-abi.md), [реальный аудиотест и длительный warm restart](docs/nam/audio-isr.md), [Release MAP](docs/nam/production-memory.md).
- Постоянный измеритель Audio ISR, snapshot/reset из polling. Worst observed 230444/262144 cycles/block (87.91%); 31700 абсолютный измеренный остаток, 5485 при 10% reserve до учёта dispatcher. Не WCET.
- Standalone SDRAM workspace qualification, не production qualification.

- На основе эффектов оригинальной MONO прошивки создана [независимая библиотека DSP-эффектов](sharc-cces/effect-library/README.md): 17 модулей. Библиотека интегрирована в репозиторий (dev), но не в проект CCES, Audio ISR или DSP Framework. Дальнейшая разработка эффектов ведётся на её основе. [Результаты исследования](docs/legacy_firmware/README.md) сохранены в dev.
- Парный запуск DEV_BOARD и первый SPI handshake: владелец подтвердил успешный этап 28.12.2026 после исправления SPIA. [Контракт и диагностика](docs/spi-control-v1.md).

## DSP module framework

- [Статическая цепочка, интерфейс модулей и NAM lifecycle](docs/dsp-module-framework.md): реализовано, focused host tests GCC/UBSan PASS, требуется target acceptance (обычная и baked сборки, переключение, MAP, ISR budget). Без динамического графа.

## Управление STM32 ↔ SHARC: расширенная приёмка

- [Связанные исходники SPI v1](docs/spi-control-v1.md) проверены на хосте с очередью STM32, типизированными записями MASTER и отдельной телеметрией. DEV_BOARD: успешный этап подтверждён владельцем; отдельно проверить MONO, перезапуск, параметры и повторную загрузку.
- До подключения остальных модулей провести аудит ID (SYS=0, MASTER=1, NAM=2), типов, диапазонов и включения в общем снимке модуля.

1. [Запуск и перезапуск](docs/sharc-dsp.md) и [SPI](docs/spi-control-v1.md) реализованы для DEV_BOARD и MONO. Сформировать `Pangaea_CP100FX_NAM_DEV.ldr` и `Pangaea_CP100FX_NAM_MONO.ldr` в режиме SPI Master Boot. На стенде проверить холодный старт без CCES, смену владельца SPI, первые INFO и MASTER без чтения, DXE через CCES при работающей STM32, прерывание кадра, MAP и ISR. Пресеты и IR отложены.
2. [Загрузка N2P1 и смена профиля](docs/control-architecture.md) реализованы, проверены на хосте с имитацией ядра. На стенде проверить два реальных профиля, ошибку до ACTIVATE, переход через сухой сигнал и MASTER во время передачи. Затем при необходимости сравнить N2P1, N2 и порядок SIMD без адресов по времени до звука и SRAM.
3. В [контракте управления](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/docs/control-architecture.md) разделены адреса SPI и внутренние ID цепочки. До расширения control_write зафиксировать отображение и типы значений. При добавлении модулей подключать соответствующие сечения PREAMP, AMP, CAB1 и CAB2. Сохранить SPI в основном цикле.
4. Повторить MAP/target timing при изменении тракта, прогон реального audio/DMA, проверить cold/warm READY и модель после передачи. Квалифицировать production SDRAM только при необходимости и после проверки D4.
5. Оптимизировать Full при необходимости (ориентир 7000 cycles/sample для kernel), развивать A2-Lite 3ch отдельным schedule, затем A1 и другие модули. Не реанимировать закрытые ring-SIMD, x2 и microkernel эксперименты.

Фиксированные ограничения: 400 MHz DEV_BOARD, fs 48828.125 Hz, 32 stereo frames, one audio ISR + polling, горячие данные только SRAM. Серийная частота 48 kHz; не переносить hardware timing между платами.

## Дальнейшие задачи

- Тюнер и USB. Сохранить основную частоту аудио, проверить отдельный поток чистого входа, фильтрацию и децимацию.
- Delay. Предусмотреть единый TIME_MS u16 LE, согласовать пределы, применение на границе блока и хранение хвоста. Синхронизацию Tap Tempo проектировать вместе со STM32.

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
