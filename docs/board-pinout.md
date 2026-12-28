# DEV_BOARD PN_EB_V1A — распиновка

| Сигнал | SHARC | STM32F405 | Соединение на плате |
|---|---|---|---|
| MCLK | DAI_P08, выход PCG | PC7 / MCLKI, вход (не включать AF/output) | **Перемычка XP2 pin 30 (MCLKI) ↔ XP2 pin 43 (DAI_P08)** |
| BICK | DAI_P06, выход PCG | PB3 / I2S3_CK | Через RN11, 22 Ω |
| LRCK | DAI_P09, выход PCG | PA15 / I2S3_WS | Через RN11, 22 Ω |
| ADC data (SDTO) | DAI_P10 → SPORT3 RX | — | Через RN12, 22 Ω |
| DAC data (SDTI) | SPORT0 TX → DAI_P20 | — | Через RN12, 22 Ω |
| SHARC READY | DAI_P07, выход | PC15, вход | Через RN10, низкий в покое, высокий разрешает тело SPI |
| SHARC RESET | RESET | PC0 | Сеть RESET_DSP через D6, не использовать для ADC педали |
| SHARC SPI CS | DPI_P05 | PB14 | XP4 pin 9 |
| SHARC SPI MOSI | DPI_P01 | PC3 / SPI2_MOSI | XP4 pin 8 |
| SHARC SPI MISO | DPI_P02 | PC2 / SPI2_MISO | XP4 pin 7 |
| SHARC SPI CLK | DPI_P03 | PB13 / SPI2_SCK | XP4 pin 10 |
| AK4621 PDN | — | PB8 | Прямое соединение |
| AK4621 CS | — | PB9 | Прямое соединение |
| AK4621 control CLK | — | PB13 / SPI2_SCK | Общая SPI2 линия |
| AK4621 control DATA | — | PC3 / SPI2_MOSI | Общая SPI2 линия |

## Отличия от MONO_MODEL / STEREO_MODEL

Сверены листы 1 PN_EB_V1A (RN15/RN16) и PN_FX_V2B_Mod01 (RN14D). На обеих платах DPI_P01/02/03/05 соответствуют MOSI/MISO/SCK/CS. XP4 на DEV_BOARD даёт точки измерения. Во время SPI Master Boot SHARC управляет SCK и CS (SPI_FLG0), STM32 передаёт LDR по MISO. В рабочем режиме STM32 тактирует шину и выбирает SHARC. На MONO MCLK идёт с DAI_P08 через RN12D. Стереовариант STM32 использует отдельный прежний образ.

| Назначение | DEV_BOARD PN_EB_V1A | MONO PN_FX_V2B_Mod01 |
|---|---|---|
| SHARC BICK | DAI_P06 | DAI_P05 |
| ADSP CLKIN | 25 MHz | 24.576 MHz |
| STM32 SHARC READY | PC15 | PB9 |
| STM32 SHARC RESET | PC0 | PA0 |
| STM32 SHARC CS | PB14 | PA1 |
| STM32 AK4621 PDN | PB8 | PA10 |
| STM32 AK4621 CS | PB9 | PC7 |
| STM32 encoder A/B/button по схеме | PC4 / PC5 / PC6 | PC14 / PC13 / PC15 |

На PN_FX_V2B_Mod01 и PN_FXS_V3A подписаны PC13=ENC_B и PC14=ENC_A. В серийном коде STM32 переменные фаз названы наоборот. До проверки направления вращения на плате сохранить прежнюю обработку.

**Перемычка для DEV_BOARD:** соединить XP2 pin 30 (MCLKI) с XP2 pin 43 (DAI_P08). Остальные перечисленные аудиосигналы на схеме соединены через RN11/RN12 или напрямую; дополнительных перемычек по этой схеме не требуется.

## SDRAM на DEV_BOARD и STEREO

Сверены лист 1 предоставленной схемы `PN_EB_V1A-circuit.PDF` (D2.2, D4) и лист 1 [PN_FXS_V3A, STEREO Rev. 3A](PN_FXS_V3A-circuit.PDF) (D1D.2, D4D). На обеих схемах ADSP-21489 в корпусе LQFP_EP на 176 выводов и MT48LC16M16 (16M × 16, 32 МиБ). Эта таблица SDRAM относится только к двум перечисленным схемам. Отдельная сверка MONO: [разводка MONO](legacy_firmware/mono-hardware.md).

| Цепь | DEV_BOARD | STEREO |
|---|---|---|
| MS0 → /CS (вывод 19 памяти) | RN9 22 Ом, подтяжка R6 10 кОм | RN9D 22 Ом, R6D 10 кОм |
| ADDR18 → BA1 | RN15 **22 Ом** | R25D **27 Ом** |
| SDCLK → CLK | R5 27 Ом | R5D 27 Ом |
| CLKIN процессора | ZQ2 **25 МГц** | **24,576 МГц** |

На обеих платах ADDR17 → BA0, ADDR0…9 и ADDR11…12 идут на одноимённые адреса, SDA10 → A10/AP. DATA0…15 соответствуют DQ0…15. SDDQM управляет обеими масками DQML и DQMH. SDCKE, SDWE, SDRAS и SDCAS идут на CKE, /WE, /RAS и /CAS. Различие резисторов BA1 не требует менять карту адресов или выбор MS0. Частоту SDCLK и refresh рассчитывать по CLKIN и PLL конкретной платы.

## Как определить версию ADSP-21489

На схеме DEV_BOARD указана базовая модель D2. Полный код смотреть на корпусе или в спецификации комплектации. По [Analog Devices, Rev. I, Ordering Guide, стр. 71](https://www.analog.com/media/en/technical-documentation/data-sheets/ADSP-21483_21486_21487_21488_21489.pdf) для корпуса на 176 выводов действуют следующие пределы CCLK.

| Маркировка после ADSP-21489 | Максимум CCLK |
|---|---|
| KSWZ-3B, BSWZ-3B | 350 МГц |
| KSWZ-4B, BSWZ-4B | 400 МГц |
| KSWZ-5B | 450 МГц при выполнении условий SVS |

В Register Browser регистр REVPID показывает семейство (биты 3…0 равны 6 для ADSP-2148x) и ревизию кристалла (биты 7…4, HRM табл. 24-17). Скоростной класс в нём не закодирован. PMCTL показывает конфигурацию тактирования. На DEV_BOARD при CLKIN 25 МГц и PMCTL = 0x00C20010 расчётная CCLK равна 400 МГц. Для -3B это превышение предела.

Для 401…450 МГц Analog Devices требует установить индивидуальное напряжение SVSNOM из SVS_DAT после старта при номинальных 1,10 В (Operating Conditions, примечание 2, EE-357). На листе 3 DEV_BOARD у D3P NCP3170B виден фиксированный делитель R18P/R14P в цепи VDDINT. Управление напряжением по SVS на схеме не обнаружено. Даже для -5B не переходить на 450 МГц без проверки реализации SVS. Расчёт бюджета NAM для 450 МГц не подтверждает доступность этого режима на плате.
