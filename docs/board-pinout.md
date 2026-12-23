# DEV_BOARD PN_EB_V1A — распиновка

| Сигнал | SHARC | STM32F405 | Соединение на плате |
|---|---|---|---|
| MCLK | DAI_P08, выход PCG | PC7 / MCLKI, вход (не включать AF/output) | **Перемычка XP2 pin 30 (MCLKI) ↔ XP2 pin 43 (DAI_P08)** |
| BICK | DAI_P06, выход PCG | PB3 / I2S3_CK | Через RN11, 22 Ω |
| LRCK | DAI_P09, выход PCG | PA15 / I2S3_WS | Через RN11, 22 Ω |
| ADC data (SDTO) | DAI_P10 → SPORT3 RX | — | Через RN12, 22 Ω |
| DAC data (SDTI) | SPORT0 TX → DAI_P20 | — | Через RN12, 22 Ω |
| SHARC READY | DAI_P07, выход | PC15, вход | Прямое соединение |
| SHARC RESET | RESET | PC0 | Сеть RESET_DSP через D6 |
| SHARC SPI CS | DPI_P01 | PB14 | XP4 pin 9 |
| SHARC SPI MOSI | DPI_P02 | PC3 / SPI2_MOSI | XP4 pin 8 |
| SHARC SPI MISO | DPI_P03 | PC2 / SPI2_MISO | XP4 pin 7 |
| SHARC SPI CLK | DPI_P04 | PB13 / SPI2_SCK | XP4 pin 10 |
| AK4621 PDN | — | PB8 | Прямое соединение |
| AK4621 CS | — | PB9 | Прямое соединение |
| AK4621 control CLK | — | PB13 / SPI2_SCK | Общая SPI2 линия |
| AK4621 control DATA | — | PC3 / SPI2_MOSI | Общая SPI2 линия |

## Отличия от MONO_MODEL / STEREO_MODEL

Значения MONO/STEREO ниже — текущие legacy-настройки firmware. Схемы серийных плат для этой сверки не предоставлены.

| Назначение | DEV_BOARD PN_EB_V1A | MONO/STEREO firmware |
|---|---|---|
| SHARC BICK | DAI_P06 | DAI_P05 |
| ADSP CLKIN | 25 MHz | 24.576 MHz |
| STM32 SHARC READY | PC15 | PB9 |
| STM32 SHARC RESET | PC0 | PA0 |
| STM32 SHARC CS | PB14 | PA1 |
| STM32 AK4621 PDN | PB8 | PA10 |
| STM32 AK4621 CS | PB9 | PC7 |
| STM32 encoder A/B/button | PC4 / PC5 / PC6 | PC13 / PC14 / PC15 |

**Перемычка для DEV_BOARD:** соединить XP2 pin 30 (MCLKI) с XP2 pin 43 (DAI_P08). Остальные перечисленные аудиосигналы на схеме соединены через RN11/RN12 или напрямую; дополнительных перемычек по этой схеме не требуется.
