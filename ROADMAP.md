# CP100FX — Roadmap

## Завершено

- DEV_BOARD SPORT3 RX / SPORT0 TX, PCG, AK4621, READY и базовый звук.
- A2-Full folded: [trained parity и ABI](docs/nam/trained-abi.md), [реальный аудиотест и длительный warm restart](docs/nam/audio-isr.md), [Release MAP](docs/nam/production-memory.md).
- Постоянный измеритель Audio ISR, snapshot/reset из polling. Worst observed 230444/262144 cycles/block (87.91%); 31700 абсолютный измеренный остаток, 5485 при 10% reserve до учёта dispatcher. Не WCET.
- Standalone SDRAM workspace qualification, не production qualification.

## Следующий этап: STM32 → SHARC модели

1. Согласовать framing, word order, CRC, size, ошибки и flow control в обоих репозиториях. Не переиспользовать IR/preset packets без спецификации.
2. Передавать canonical N2P1 во staging; полная проверка до записи горячих данных. Один active model, запрет concurrent mutation. Безопасное выключение inference, load/reset/prewarm вне активного ISR, публикация активации на границе блока, bypass/failure handling.
3. Подключить управление DSP и телеметрию загрузки из foreground, не увеличивать SPI работу в ISR.
4. Повторить MAP/target timing при изменении тракта, прогон реального audio/DMA, проверить cold/warm READY и модель после передачи. Квалифицировать production SDRAM только при необходимости и после проверки D4.
5. Оптимизировать Full при необходимости (ориентир 7000 cycles/sample для kernel), развивать A2-Lite 3ch отдельным schedule, затем A1 и другие модули. Не реанимировать закрытые ring-SIMD, x2 и microkernel эксперименты.

Фиксированные ограничения: 400 MHz DEV_BOARD, fs 48828.125 Hz, 32 stereo frames, one audio ISR + polling, горячие данные только SRAM. Серийная частота 48 kHz; не переносить hardware timing между платами.

## Independent FX library and archived research

Reverse engineering closed for sonic reconstruction; library in dev, 17 host-verified independent effects. Keep out of Audio ISR and CCES source roots until explicit integration decision. Framework/interface and paired control qualification proceed separately. Future per-effect target memory/timing, FIRA/IIRA, listening, full preset resource transaction and SDRAM admission remain open. See [current decisions](docs/legacy_firmware/library-decisions.md) and [design notes](docs/design/README.md). Do not merge rejected integration.
