# Первичный bring-up: проходной аудиотракт

**Этап:** проверка на отладочной плате DEV_BOARD по схеме PN_EB_V1A.  
**Цель:** подтвердить физический тракт AK4621 ADC → ADSP-21489 → AK4621 DAC до начала разработки DSP-эффектов.

## Что именно проверяем

Стерео аудиоданные должны пройти через SHARC: codec SDTO → DAI_P10 → SPORT3 RX/DMA → обработка блока → SPORT0 TX/DMA → DAI_P20 → codec SDTI. На текущем этапе `cp100fx_process_block()` применяет master/expression gain. Поэтому это **масштабируемый pass-through**, а не bit-exact wire bypass. При стандартном standalone старте master volume равен 32/127, expression — 127/127; выходной уровень ниже входного.

## Текущая конфигурация в коде

Источник: `sharc-cces/source/cp100fx_config.h`.

| Параметр | Значение | Статус |
|---|---:|---|
| Processor | ADSP-21489 | Цель проекта |
| Board | PN_EB_V1A DEV_BOARD | По приложенной схеме |
| Sample rate | 48.828125 kHz | Расчёт: 25 MHz / 512; ранее измерено владельцем около 48.83 kHz |
| Sample width | 24 bit | Требование; формат SPORT настроен на 24-bit |
| MCLK | 25 MHz | Расчётное ожидание на DAI_P08; требуется перемычка XP2-30↔XP2-43 к MCLKI |
| BICK | 3.125 MHz | Расчётное ожидание на DAI_P06 |
| LRCK | 48.828125 kHz | Расчётное ожидание на DAI_P09 |
| I2S slots | 2 × 32 bit | Код предполагает BICK = 64 fs |
| DMA block | 32 stereo frames | 655.36 µs при 48.828125 kHz |
| Standalone | `CP100FX_STANDALONE_BRINGUP=1` | Значение по умолчанию |
| Startup gain | `CP100FX_BRINGUP_MASTER_VOLUME=32` | 32/127; не unity |

Частоты в таблице не считать измеренными до записи результата осциллографа в чек-лист. Clock ownership, LRCK phase, slot alignment и SPORT edge settings должны быть подтверждены на плате.

## Путь данных и исходники

1. `cp100fx_platform_init_safe()` — готовит ready GPIO, runtime SPI routes/peripheral, codec data routes и запускает PCG clocks.
2. `cp100fx_audio_hw_start_dma()` — подготавливает два RX и два TX блока, настраивает SPORT3 RX и SPORT0 TX chained DMA.
3. `audio_dma_isr()` — получает завершённую RX половину, извлекает signed 24-bit L/R, вызывает audio callback и записывает TX половину.
4. `cp100fx_audio_dma_callback()` → `cp100fx_process_block()` — текущий gain-scaled stereo pass-through.

Файлы для точечного чтения:
- `cp100fx_app.c` — standalone ветка и старт.
- `cp100fx_config.h` — частоты, frame count, standalone gain.
- `cp100fx_sru_data_routes.c` — DAI/SPORT/PCG connections.
- `cp100fx_audio_hw.c` — SPORT, DMA, ISR, 24-bit pack/unpack.
- `cp100fx_audio.c` — цифровая обработка.
- `cp100fx_platform.c` — init sequencing.
- `sharc-cces/README.md` — CCES project/build details.

## Standalone mode: взаимодействие с STM32

При `CP100FX_STANDALONE_BRINGUP=1` SHARC не принимает startup preset stream и не выполняет runtime SPI polling. SPI routes и SPIA slave всё ещё инициализируются платформенным init, но ready-пульсы не выдаются из main loop.

В связанной ветке STM32 `test/shrac-standalone-bringup` выбор `MODIFICATION=DEV_BOARD` пропускает `SHARC_StartupLoad()` и `SHARC_LoadAllData()`. STM32 настраивает SPI2 master для AK4621 и не ожидает ready от SHARC. I2S3 на STM32 настроен как slave; clock master в этом сценарии — SHARC PCG.

## Что подтвердить на железе

Порядок — от низкого риска к аудио:

1. **Безопасность и старт:** минимальный аналоговый уровень, корректное питание, JTAG attach/run, нет исключения/зависания.
2. **Тактирование:** измерить MCLK, BICK, LRCK на DAI_P08/P06/P09. На DEV_BOARD MCLK проходит к AK4621 через перемычку XP2 pin 30 (MCLKI) ↔ pin 43 (DAI_P08). Записать частоты и осциллограммы/результаты в `Hardware_test_checklist.md`.
3. **Формат:** проверить BICK/LRCK phase, I2S one-bit delay, 24-bit payload в 32-bit slots, левый/правый канал, polarity/edge.
4. **RX:** подать тихий тестовый сигнал, проверить SDTO и изменение RX buffers/counters.
5. **TX:** проверить SPORT0 TX, SDTI и выход кодека; начать с безопасного уровня.
6. **Стабильность:** длительный прогон, отсутствие треска/периодических артефактов, DMA overrun/underrun, пропусков/дублирования каналов. Проверить DMA half-buffer ownership и timing budget.
7. Только после стабильного pass-through переходить к интеграции runtime SPI/STM32. SPI boot и SDRAM — отдельные последующие этапы.

## Открытые вопросы

- **AK4621 clock mode:** STM32 `CODEC_Start()` в текущем Pangaea source отправляет `0xA103`, `0xA381`, `0xA265`. Значение `0x65` в регистре 02h ранее интерпретировано в проектных заметках как double-speed/256 fs; это требует сверки с актуальной таблицей AK4621 datasheet и измерением LRCK. Не менять частоты SHARC до подтверждения.
- **Clock ownership:** STM32 I2S3 настроен как slave и не выдаёт clocks; SHARC PCG должен выдавать MCLK/BICK/LRCK. На DEV_BOARD BICK подключён к DAI_P06, а MCLKI кодека требует перемычки от DAI_P08.
- **SPORT framing:** `CKRE`, `L_FIRST`, `SLEN24` и соответствие 24-bit payload в 32-bit slots пока являются настройками-кандидатами.
- **DMA ownership:** ISR определяет завершённую половину по DMA index; подтвердить на железе, что TX не читает буфер в момент перезаписи.
- **Аналоговая часть:** уровень/шум/клиппинг и soft-mute должны проверяться вместе с цифровым трактом.

## Границы этапа

Не реализовывать эффекты, convolution/IR processing, preset storage на SHARC, SDRAM и SPI boot в рамках текущего bring-up. Протокольный parser и SPI slave сохранены, но сейчас вторичны. После прохождения аудиотракта владелец определит следующий этап.

## Фактическая последовательность инициализации (код на ветке standalone-bringout)

Ниже зафиксировано текущее поведение исходников; это описание, не исправление:

1. `main()` вызывает `cp100fx_audio_init()`.
2. `cp100fx_platform_init_safe()`:
   - переводит DAI_P07 (ready) в idle-high;
   - настраивает SRU routes runtime SPIA и инициализирует SPIA slave;
   - настраивает data routes AK4621 ↔ SPORT;
   - запускает PCG clocks (MCLK/BICK/LRCK).
3. При `CP100FX_STANDALONE_BRINGUP=1` startup-пары от STM32 не принимаются, ready handshake не выполняется и runtime SPI не опрашивается.
4. Затем `cp100fx_platform_start_audio_dma()` настраивает SPORT3 RX / SPORT0 TX и chained DMA.
5. После успешного старта DMA устанавливается `CP100FX_BRINGUP_MASTER_VOLUME`, затем main остаётся в бесконечном цикле.

Важно: standalone сейчас отключает SPI-обмен в основном цикле, но **не исключает инициализацию SPIA** из `cp100fx_platform_init_safe()`. Также PCG clocks запускаются до SPORT/DMA и независимо от того, успел ли STM32 настроить AK4621.

### Инициализация AK4621 на стороне STM32 — открытые вопросы

SHARC не выполняет запись управляющих регистров AK4621. Настройка кодека находится в STM32 firmware. В связанной ветке STM32 `test/shrac-standalone-bringup` процедура `CODEC_Init()` отправляет `0xA103`, `0xA381`, `0xA265` в указанном порядке; отдельного последующего вызова «окончательного старта кодека» в просмотренном `main.cc` не обнаружено.

Зафиксировать для дальнейшей проверки, не меняя сейчас STM32 или SHARC-код:

- По описанию AK4621, clock/interface register (02h) должен программироваться, пока ADC/DAC reset удерживается; затем reset снимается записью в register 01h. Текущий порядок отправляет `0xA381` до `0xA265`, поэтому запись формата/clock может происходить уже после снятия reset и не примениться.
- SPI2 в reference STM32 настроен как master, 16-bit, MSB-first, CPOL=High, CPHA=2Edge (mode 3). Полярность/фаза и размер слова согласуются с последовательным интерфейсом AK4621, но фактическая частота SPI2 требует отдельной проверки: общий SPI2 prescaler `/2` может превышать предел CCLK кодека 5 MHz в зависимости от PCLK1.
- В DEV_BOARD SHARC запускает MCLK/BICK/LRCK при своей платформенной инициализации. MCLK на AK4621 физически не появится без перемычки XP2-30↔XP2-43. Момент появления clocks относительно PDN/reset и записи регистров кодека важен; SHARC не синхронизирован с завершением STM32 `CODEC_Init()`.

Эти пункты — анализ исходников и документации, а не подтверждённая причина текущего отсутствия цифрового потока. Порядок регистров, скорость SPI и reset sequence намеренно не исправлялись в этой задаче.
