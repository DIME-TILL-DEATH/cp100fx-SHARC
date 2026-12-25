# cp100fx-SHARC

Прошивка ADSP-21489 для CP100FX. Основной проект [sharc-cces/](sharc-cces/). STM32F405 управляет устройством, SHARC обрабатывает аудио, AK4621 — стерео ADC/DAC. Базовый аудиотракт DEV_BOARD PN_EB_V1A подтверждён владельцем на устройстве.

**[Профиль A2-Full при 400 МГц](docs/nam/profile-400.md)**. По умолчанию Release запускает штатный аудиотракт без NAM. Профиль включается отдельно. На DEV_BOARD вариант folded занял максимум 227 805 тактов из 262 144 на блок (запас 13,10%). На синтетической модели выход совпал с baseline побитно. Проверка обученных весов на плате и замер полного аудиотракта ещё предстоят.

Базовую идею оптимизации вычислений NAM на SHARC мы заимствовали у [nocaseguy](https://github.com/nocaseguy), автора [hx-stomp-nam](https://github.com/nocaseguy/hx-stomp-nam). Для CP100FX мы адаптировали SIMD-ядро A2-Full и упаковку весов, затем разработали варианты scheduled и folded. [Исходные файлы и лицензия](THIRD_PARTY_NOTICES.md).

- [Совместный запуск с STM32](docs/sharc-dsp.md) — обновить обе прошивки DEV_BOARD.
- [Карта памяти и проверка SDRAM](docs/nam/production-memory.md) — конфигурации CCES, размещение NAM, диагностика.
- [AGENTS.md](AGENTS.md) — инженерные правила.
- [Handoff.md](Handoff.md) — актуальное состояние.
- [ROADMAP.md](ROADMAP.md) — этапы развития.
- [docs/README.md](docs/README.md) — технические документы, включая [A2-Full](docs/nam/a2-full-sharc-plan.md) и [N2P1](docs/nam/a2-full-n2p1-format.md).
- [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) — GPL attribution HX adaptation.

Аппаратная база: [pinout](docs/board-pinout.md), [electrical/firmware guide](docs/sharc-electrical-and-firmware-guide.md), [STM32 ↔ SHARC protocol](docs/sharc-dsp.md).

STM32: [DIME-TILL-DEATH/pangaea_cp100fx](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx).
