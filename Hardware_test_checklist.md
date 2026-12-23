# Чек-лист первичных аппаратных проверок — CP100FX DEV_BOARD PN_EB_V1A

**Текущий этап:** автономный pass-through аудио на ADSP-21489 (JTAG).  
**Сборка:** `sharc-cces`, Debug, `CP100FX_STANDALONE_BRINGUP=1`, конфигурация `DEV_BOARD`.  
**Цель:** AK4621 ADC → SHARC SPORT3 RX/DMA → volume-scaled callback → SPORT0 TX/DMA → AK4621 DAC. Это пока не проверенный bit-exact bypass.

## 0. Точки измерения и подключения DEV_BOARD

Измерять сигналы на соответствующих выводах SHARC DAI либо на доступных участках этих сетей платы. Номера выводов XP2 для BICK/LRCK/SDTO/SDTI в этом чек-листе не указываются: они не подтверждены отдельной таблицей разъёма.

| Сигнал | Точка на SHARC | Сеть платы / куда приходит | Примечание |
|---|---|---|---|
| MCLK | DAI_P08 | MCLKI, AK4621 pin 10 | Для связи с кодеком установить перемычку XP2 pin 43 (DAI_P08) ↔ XP2 pin 30 (MCLKI) |
| BICK | DAI_P06 | BCLK, AK4621 pin 12 | Через RN11, 22 Ω; не DAI_P05 на DEV_BOARD |
| LRCK | DAI_P09 | LRCLK, AK4621 pin 11 | Через RN11, 22 Ω |
| ADC data | DAI_P10 | SDTO, AK4621 pin 13 | Через RN12, 22 Ω; направление codec → SHARC |
| DAC data | DAI_P20 | SDTI, AK4621 pin 14 | Через RN12, 22 Ω; направление SHARC → codec |
| SHARC READY | DAI_P07 | STM32 PC15 | Для текущего standalone pass-through не является тестовой точкой аудиоклоков |
| SHARC RESET | RESET | STM32 PC0 / RESET_DSP | Не путать с аудиосигналами |

**Важно:** на DEV_BOARD BICK выведен на DAI_P06. DAI_P05 относится к сохранённому legacy mapping MONO_MODEL/STEREO_MODEL и не должен использоваться как тестовая точка BICK для PN_EB_V1A. MCLK на входе AK4621 появится только при установленной перемычке XP2-30 ↔ XP2-43. STM32 PC7/MCLKI должен оставаться входом/Hi-Z; STM32 не должен одновременно управлять MCLKI.

## 1. JTAG и базовое выполнение

| # | Проверка | Ожидаемо | Результат |
|---|---|---|---|
| 1.1 | Run, подождать 5 s, Halt | PC в исполняемом коде | + |
| 1.2 | Несколько Halt/Run | PC меняется, ядро продолжает работу | + |
| 1.3 | Call Stack / Disassembly | Нет очевидного stack overflow/прыжка в пустую память | + |
| 1.4 | Исключения/illegal instruction/stack | Нет неожиданных exception | |
| 1.5 | `cp100fx_stats` | Счётчики ошибок/состояние соответствуют ожидаемому | |
| 1.6 | `cp100fx_platform_start_audio_dma` | Старт DMA завершается один раз, ISR затем работает | + если поставить breakpoint в прерывание, оно постоянно срабатывает |

## 2. Такты и формат аудио

Измерять осциллографом на точках из раздела 0. Значения ниже — расчётные ожидания для DEV_BOARD с CLKIN 25 MHz, а не подтверждённые измерения, кроме явно записанного результата.

| # | Точка измерения | Ожидаемо | Результат / заметка |
|---|---|---|---|
| 2.1 | DAI_P08 / MCLK | 25 MHz | 25 MHz |
| 2.2 | DAI_P06 / BICK | 3.125 MHz (64 × fs) | 3.125 MHz |
| 2.3 | DAI_P09 / LRCK | 48.828125 kHz (25 MHz / 512) | 48,59 kHz — повторно измерить и уточнить расхождение с расчётом |
| 2.4 | DAI_P06 ↔ DAI_P09 / BICK и LRCK | 2 × 32-bit slots, корректная I2S фаза | фаза корректная, но вижу смещение на уровень LRCK (уровень 1 и 0); на платах в серии со старой прошивкой такого нет |
| 2.5 | DAI_P10 / SDTO → SPORT RX | Левый/правый каналы и 24-bit sign extension корректны | постоянный 0 |
| 2.6 | SPORT TX → DAI_P20 / SDTI | SDTI содержит ожидаемые L/R sample без сдвига/перестановки | постоянный 0 |
| 2.7 | Clock ownership / DAI_P06, DAI_P09 | Нет двух драйверов LRCK/BICK; уровни и фронты корректны | вижу стабильный клок 48,59 kHz, но по верху идёт «борода» BICK |

Соотношения для текущей конфигурации: MCLK/LRCK = 512, BICK/LRCK = 64. Номинальная частота LRCK из делителя равна 48.828125 kHz; не округлять её до 48 kHz при сравнении с измерением.

## 3. Реальный проход звука

| # | Проверка | Ожидаемо | Результат |
|---|---|---|---|
| 3.1 | Тихий тестовый сигнал на входе | Сигнал виден на SDTO / RX buffer | |
| 3.2 | Цифровой RX→callback→TX | L/R сохраняются, ожидаемый gain 32/127 | |
| 3.3 | Аналоговый выход | Слышимый чистый сигнал без устойчивого шума/искажений | |
| 3.4 | Уровень | Нет clipping; аналоговый выход безопасен | |
| 3.5 | Каналы | L/R не перепутаны, нет перекрёстного/пропавшего канала | |
| 3.6 | Длительный прогон | Нет периодических щелчков, выпадений, DMA overrun/underrun | |
| 3.7 | DMA buffer ownership | RX/TX half-buffer не читается/перезаписывается одновременно | |

## 4. Что сейчас не проверяем

- Runtime SPI/ready handshake с STM32.
- SPI Master Boot через `.ldr`.
- IR/preset bulk transfer.
- DSP-эффекты и convolution.
- SDRAM.

Перед переходом к этим пунктам нужен подтверждённый стабильный аудиопроход и согласованный следующий план.

## Открытый вопрос по кодеку

Текущий STM32 reference [codec.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/test/shrac-standalone-bringup/src/application/periphery/codec.cc) отправляет AK4621 слова `0xA103`, `0xA381`, `0xA265`. Интерпретацию `0x65` в регистре 02h не считать окончательной без сверки с datasheet. Для текущего DEV_BOARD clock plan измеренная/ожидаемая частота LRCK должна сопоставляться с MCLK 25 MHz; отдельно подтвердить выбранный CKS/DFS режим AK4621. Не делать вывод о режиме кодека только по частоте кварца.

## Связанный STM32 код (DEV_BOARD)

- [main.cc — startup order](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/test/shrac-standalone-bringup/src/application/main.cc)
- [sharc.cc — DEV_BOARD RESET_DSP PC0, READY PC15, ADSP_CS PB14](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/test/shrac-standalone-bringup/src/application/periphery/sharc.cc)
- [gpio.cc — DEV_BOARD GPIO setup, encoder PC4/PC5/PC6, MCLKI PC7 Hi-Z](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/test/shrac-standalone-bringup/src/application/periphery/gpio.cc)
- [codec.cc — AK4621 PDN PB8, CS PB9, SPI2](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/test/shrac-standalone-bringup/src/application/periphery/codec.cc)
- [Распиновка DEV_BOARD PN_EB_V1A](docs/board-pinout.md)
