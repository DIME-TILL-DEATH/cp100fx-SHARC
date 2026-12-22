# Чек-лист первичных аппаратных проверок — CP100FX Rev. 3A

**Текущий этап:** автономный pass-through аудио на ADSP-21489 (JTAG).  
**Сборка:** `sharc-cces`, Debug, `CP100FX_STANDALONE_BRINGUP=1`.  
**Цель:** AK4621 ADC → SHARC SPORT3 RX/DMA → volume-scaled callback → SPORT0 TX/DMA → AK4621 DAC. Это пока не проверенный bit-exact bypass.


## 1. JTAG и базовое выполнение

| # | Проверка | Ожидаемо | Результат |
|---|---|---|---|
| 1.1 | Run, подождать 5 s, Halt | PC в исполняемом коде | + |
| 1.2 | Несколько Halt/Run | PC меняется, ядро продолжает работу | + |
| 1.3 | Call Stack / Disassembly | Нет очевидного stack overflow/прыжка в пустую память | + |
| 1.4 | Исключения/illegal instruction/stack | Нет неожиданных exception | + |
| 1.5 | `cp100fx_stats` | Счётчики ошибок/состояние соответствуют ожидаемому | |
| 1.6 | `cp100fx_platform_start_audio_dma` | Старт DMA завершается один раз, ISR затем работает | + если поставить breakpoint в прерывание, оно постоянно срабатывает |

## 2. Такты и формат аудио

Измерять осциллографом на SHARC pins. Значения ниже — расчётные ожидания конфигурации, не подтверждённые измерения.

| # | Точка | Ожидаемо | Результат |
|---|---|---|---|
| 2.1 | DAI_P08 / MCLK | 24.576 MHz | 25MHz |
| 2.2 | DAI_P05 / BICK | 3.072 MHz (64 × 48 kHz) | 3.125 MHz |
| 2.3 | DAI_P09 / LRCK | 48 kHz | 48,59 kHz |
| 2.4 | BICK ↔ LRCK | 2 × 32-bit slots, корректная I2S фаза | фаза корректная, но вижу смещение на уровень LRCK (уровень 1 и 0), на платах в серии со старой прошивкой такого нет|
| 2.5 | SPORT RX | Левый/правый каналы и 24-bit sign extension корректны | постоянный 0 |
| 2.6 | SPORT TX | SDTI содержит ожидаемые L/R sample без сдвига/перестановки | постоянный 0 |
| 2.7 | Clock ownership | Нет двух драйверов LRCK; уровни и фронты корректны | вижу стабильный клок 48,59, но по верху идет "борода" BICLK |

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

Текущий STM32 reference [codec.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/periphery/codec.cc) отправляет AK4621 слова `0xA103`, `0xA381`, `0xA265`. Ранее `0x65` трактовалось как double-speed/256 fs, что при MCLK 24.576 MHz условно соответствует 96 kHz. Это не считать окончательным выводом без проверки datasheet. Измерить LRCK и сверить CKS/DFS по AK4621EF datasheet.

## Связанный STM32 код

- [main.cc — startup order](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/main.cc)
- [sharc.cc — boot, ready, SPI protocol](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/periphery/sharc.cc)
- [gpio.cc — PB9, PA0, PA1, SPI pin setup](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/periphery/gpio.cc)
- [codec.cc — AK4621 setup](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/periphery/codec.cc)
