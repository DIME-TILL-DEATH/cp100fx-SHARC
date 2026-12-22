# Документация CP100FX SHARC

Начинать с коротких документов; подробные материалы открывать по задаче.

| Документ | Когда читать |
|---|---|
| [AGENTS.md](AGENTS.md) | Правила и навигация для AI-агента; читать в начале сессии |
| [bring-up-pass-through.md](bring-up-pass-through.md) | Текущий этап: автономный проход звука, такты, DMA, критерии проверки |
| [board-pinout.md](board-pinout.md) | DEV_BOARD PN_EB_V1A: pin map и перемычки для подключения SHARC/STM32/AK4621 |
| [sharc-electrical-and-firmware-guide.md](sharc-electrical-and-firmware-guide.md) | Нужны схема, распиновка, питание, codec/clock ownership или boot |
| [sharc-dsp.md](sharc-dsp.md) | Нужны команды STM32, SPI, preset/IR transfer или runtime параметры |
| [PN_FXS_V3A-circuit.PDF](PN_FXS_V3A-circuit.PDF) | Первоисточник схемы серийной платы (3 листа; не схема DEV_BOARD) |

Краткое состояние сессии находится в [../Handoff.md](../Handoff.md), журнал испытаний — в [../Hardware_test_checklist.md](../Hardware_test_checklist.md).

## Связанный STM32 репозиторий

[ DIME-TILL-DEATH/pangaea_cp100fx ](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx), ветка `dev`. Это reference для реального поведения управляющего MCU. Начальные файлы:

- [main.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/main.cc)
- [periphery/sharc.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/periphery/sharc.cc)
- [periphery/gpio.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/periphery/gpio.cc)
- [periphery/codec.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/periphery/codec.cc)
- [tasks/sharc_task.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/tasks/sharc_task.cc)
- [module_parameter.h](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/module_parameter.h)
- [preset.h](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/preset.h)

## Внешние технические источники

- [ADSP-214xx Hardware Reference Manual](https://www.analog.com/media/en/dsp-documentation/processor-manuals/adsp-214xx_hwr_rev1.1.pdf?isDownload=true)
- [ADSP-21489](https://www.analog.com/en/products/adsp-21489.html)
- [AK4621EF datasheet](https://www.akm.com/content/dam/documents/products/audio/audio-codec/ak4621ef/ak4621ef-en-datasheet.pdf)
- [ADI EE-243: Expert DAI](https://www.analog.com/media/en/technical-documentation/application-notes/EE243_rev7.pdf?isDownload=true)
