# MONO PN_FX Rev. 2B / Mod.01 — привязка legacy firmware

> Historical MONO firmware research, not a current implementation guide. Old research source paths, scripts, build commands and test results below describe the original investigation only; those files are not retained in dev. Maintained code and runnable tests: [effect-library](../../sharc-cces/effect-library/README.md). Current decisions: [library-decisions.md](library-decisions.md). Numerical estimates are not target measurements.

Источник: предоставленная владельцем схема `PN_FX_V2B_Mod01-circuit.PDF` (см. [identity](README.md)), лист 1 Digital, D1D.1, RN10D–RN14D, R31D–R33D; лист 2 Analog Mod.01; лист 3 Powering. Владелец подтвердил соответствие LDR этой плате. Ниже физические сети (SCHEMATIC), проверенные по увеличенному изображению листа 1, не предположенные маршруты SPORT/SPI внутри SRU. Не использовать DEV_BOARD pinout.

## SPI/boot/handshake

| Сеть | SHARC D1D.1 | STM32 D3D.1 |
|---|---|---|
| ADSP_CS | DPI_P03 (pin 40), RN14D | PA1 |
| SPI2_MOSI | DPI_P01 (pin 38), RN14D | PC3 |
| SPI2_MISO | DPI_P02 (pin 39), RN14D | PC2 |
| SPI2_CLK | DPI_P05 (pin 42), RN14D | PB13 |
| RESET_DSP | RESET pin 173 | PA0 |
| STM_PB9 / READY | DAI_P07 (pin 73), RN10D | PB9 |
| CODEC_CS | — | PC7 |
| CODEC_PDN | — | PA10 |

RN14D 22 ohm. BOOT_CFG0 pulled high, CFG1/2 low; CLK_CFG0 low, CFG1 high. ZQ2D 24.576 MHz (не 25 MHz DEV_BOARD). CLKIN pin 24, XTAL pin 25. Не считать CCLK известным без PMCTL и PLL.

## Audio and auxiliary

| Net | SHARC DAI |
|---|---|
| SPDIF | P03, R7D 27 ohm |
| STM32 I2S_CK | P01 |
| STM32 I2S_WS | P06 |
| STM32 I2S_SD | P13 |
| STM32 I2S_EXT_SD | P19 |
| AK4621 BCLK | P05 |
| AK4621 LRCLK | P09 |
| AK4621 SDTO (ADC → DSP) | P10 |
| AK4621 SDTI (DSP → DAC) | P20 |
| AK4621 MCLKI | P08 |

AK4621 D5D uses shared STM32 SPI2 CLK/MOSI with separate CODEC_CS. Confirm PCG, SPORT and SRU internal route using firmware; schematic only shows physical pins. SDRAM D4D MT48LC16M16 256 Mbit (32 MiB), MS0/SDRAM_CS, 16-bit data bus, external clock SDCLK. Validate SDRAM controller settings from original initialization, not modern DEV_BOARD.

## Светодиоды и проверка второго ISR

Лист 1, D1D.1 / XP2D:

| Net | SHARC DAI | Series |
|---|---|---|
| LED1G | P04 | RN12D 22 ohm |
| LED1R | P18 | R31D 27 ohm |
| LED2G | P17 | R32D 27 ohm |
| LED2R | P16 | R33D 27 ohm |
| LED3R | P14 | RN12D 22 ohm |

LED3G, LED4G, LED4R связаны со STM32 (PB11, PC5, PB14 соответственно). Функции цветов, активные уровни и конкретный индикатор уровня/статуса не следуют из этих сетей. OWNER: светодиод отражает сигнал и разные состояния; второй ISR может быть таймером его обслуживания. Проверить DAI pin buffer enable and output routing, DAI/SRU register writes и timer setup; сравнить bit masks в 0x12549F с P04/P14/P16/P17/P18. Установить, какие переменные уровня/клиппинга/статуса читает ISR, и откуда их записывает audio path. Не считать гипотезу подтверждённой просто наличием LED nets.

## Feedback follow-up

STM32 source establishes SPI3 slave TX and I2S3ext RX, so I2S_SD (PB5→DAI_P13) is MCU transmit and I2S_EXT_SD (DAI_P19→PB4) MCU receive in this configuration. Initial SRU/PCG and DMA decode establishes shared 48 kHz clocks: SPORT1A ADC, SPORT1B MCU RX, SPORT0A DAC, SPORT0B MCU TX. See [audio-link-and-usb](audio-link-and-usb.md) for register values, buffers and remaining runtime questions. Previous independent ~4 kHz clock hypothesis superseded. See [feedback-and-leds](feedback-and-leds.md) for timer/LED and MISO.
