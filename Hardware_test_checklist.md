# Чек-лист первичных аппаратных проверок — CP100FX DEV_BOARD PN_EB_V1A

**Текущий этап:** автономный pass-through аудио на ADSP-21489 (JTAG).  
**Сборка:** `sharc-cces`, Debug, `CP100FX_STANDALONE_BRINGUP=1`, конфигурация `DEV_BOARD`.  
**Цель:** AK4621 ADC → SHARC SPORT3 RX/DMA → volume-scaled callback → SPORT0 TX/DMA → AK4621 DAC. Это пока не проверенный bit-exact bypass.

**Тактовая проверка пройдена:** владелец подтвердил осциллографом наличие MCLK, BICK и LRCK непосредственно на AK4621. Фокус текущего этапа — получить ненулевые данные SDTO и проверить цифровой приём SHARC.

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

## 2. Цифровые данные

Такты MCLK/BICK/LRCK уже обнаружены непосредственно на AK4621. Следующий блок проверок относится к данным, а не к повторному измерению частот.

| # | Точка измерения | Ожидаемо | Результат / заметка |
|---|---|---|---|
| 2.1 | AK4621 pin 13 / SDTO → SHARC DAI_P10 | Активный поток ADC; при аналоговом входе данные не должны оставаться постоянным нулём после ADC startup | постоянный 0 по предыдущей проверке; владелец также сообщил, что активность данных на выходе кодека не наблюдается |
| 2.2 | SHARC SPORT3 RX / DMA buffer | Меняющиеся L/R samples после ADC startup | |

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

## AK4621: подтверждённая конфигурация по datasheet

STM32 `CODEC_Init()` на ветке `test/shrac-standalone-bringup` обновлён по разделу *Control Register Setup Sequence* AK4621 datasheet:

1. Импульс PDN low/high сбрасывает регистры и внутренние блоки.
2. Запись регистра 02h выполняется до снятия ADC/DAC reset: `0xA264`.
3. Затем запись `0xA103` устанавливает RSTAD=1 и RSTDA=1.
4. После снятия reset выдерживается время ADC initialization: 516 LRCK cycles (около 10.6 ms при текущей частоте).

Разбор регистра 02h, значение данных `0x64`:
- DIF2:0 = `011`: Mode 3, 24-bit I²S для SDTO и SDTI.
- CMODE=0, CKS1:0=`01`: 512fs в normal-speed mode.
- DFS1:0=`00`: normal-speed mode (32–54 kHz).

Это согласуется с DEV_BOARD: MCLK/LRCK = 25 MHz / 48.828125 kHz = 512. Прежнее значение `0x65` сохраняло I²S и 512fs selection, но DFS1:0=`01` задавало double-speed mode, не соответствующий текущей частоте LRCK. Запись `0xA381` удалена: она устанавливала SMUTE=1 и удерживала DAC в soft mute.

Ссылка на AK4621 datasheet: [AK4621, AKM, MS1258-E-02](https://mm.digikey.com/Volume0/opasdata/d220001/medias/docus/639/AK4621_Rev_Apr_2017.pdf), разделы *System Clock Input*, *Audio Serial Interface Format*, *Control Register Setup Sequence* и *Power Down & Reset*.

Это подтверждение правильности программируемых значений по datasheet, но не подтверждение того, что новая STM32 прошивка уже собрана/загружена или что SDTO заработал на плате.

## Связанный STM32 код (DEV_BOARD)

- [main.cc — startup order](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/test/shrac-standalone-bringup/src/application/main.cc)
- [sharc.cc — DEV_BOARD RESET_DSP PC0, READY PC15, ADSP_CS PB14](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/test/shrac-standalone-bringup/src/application/periphery/sharc.cc)
- [gpio.cc — DEV_BOARD GPIO setup, encoder PC4/PC5/PC6, MCLKI PC7 Hi-Z](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/test/shrac-standalone-bringup/src/application/periphery/gpio.cc)
- [codec.cc — AK4621 PDN PB8, CS PB9, SPI2](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/test/shrac-standalone-bringup/src/application/periphery/codec.cc)
- [Распиновка DEV_BOARD PN_EB_V1A](docs/board-pinout.md)
