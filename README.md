# cp100fx-SHARC

Прошивка ADSP-21489 для CP100FX Rev. 3A. Проект CrossCore Embedded Studio находится в [sharc-cces/](sharc-cces/).

**Текущий этап:** первичное тестирование на плате проходного аудиотракта AK4621 ADC → SHARC → AK4621 DAC. DSP-эффекты пока не реализуются.

Начало работы:
1. [docs/AGENTS.md](docs/AGENTS.md) — краткие правила и навигация для AI-агента.
2. [Handoff.md](Handoff.md) — состояние текущего этапа.
3. [docs/bring-up-pass-through.md](docs/bring-up-pass-through.md) — текущая архитектура аудиопрохода и план проверки.
4. [Hardware_test_checklist.md](Hardware_test_checklist.md) — результаты аппаратных проверок.
5. [docs/README.md](docs/README.md) — индекс технической документации.

STM32 reference: [DIME-TILL-DEATH/pangaea_cp100fx](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx), branch `dev`.
