# CP100FX SHARC: проект CrossCore Embedded Studio

Проект `cp100fx_sharc` для ADSP-21489; аппаратные варианты выбираются через `MONO_MODEL`, `STEREO_MODEL` или `DEV_BOARD`. Папка `sharc-cces/` и есть корень проекта CCES: рядом лежат `.project`, `.cproject`, `system.svc`, `source/` (прошивка), `system/` (сгенерированные Startup Code/LDF) и `tests/` (host-тесты, в сборку не входят).

**Статус этапа.** Текущий scope — первичное тестирование автономного проходного аудиотракта. `CP100FX_STANDALONE_BRINGUP=1` по умолчанию: SHARC не ждёт startup-поток STM32 и не опрашивает runtime SPI; SPORT/DMA обрабатывают стерео 24-bit поток с программным gain. Это не bit-exact bypass. Базовые проверки JTAG 1.1–1.3 отмечены в `../Hardware_test_checklist.md`; прохождение звука и частоты тактов не подтверждены до измерений. SPI runtime, SPI Master Boot, IR processing и SDRAM отложены.

## Выбор аппаратного варианта

Тип платы задаётся compile-time макросом в `sharc-cces/source/cp100fx_config.h`:

- `MONO_MODEL` — серийная моно-плата;
- `STEREO_MODEL` — серийная стерео-плата;
- `DEV_BOARD` — отладочная плата (default для текущего bring-up).

В CCES макрос выбранного варианта задаётся в `C/C++ Build > Settings > CrossCore SHARC Compiler > Preprocessor` (и в настройках assembler, если соответствующие исходники используют этот выбор). Одновременно должен быть задан ровно один макрос. Если ни один не задан, конфигурация автоматически выбирает `DEV_BOARD`.

Для `DEV_BOARD` схема `PN_EB_V1A` уже отражена в clock/pin map SHARC: BICK — DAI_P06, LRCK — DAI_P09, MCLK — DAI_P08 (нужна перемычка XP2-30↔XP2-43), CLKIN — 25 MHz. Для `MONO_MODEL`/`STEREO_MODEL` сохранён прежний map; схемы серийных плат в этой задаче не предоставлены, поэтому он пока не подтверждён по железу.

## Открыть и собрать

1. CCES 2.12.1: `File > Open Projects from File System...` → выбрать каталог `sharc-cces` → `Finish` (или `Import > General > Existing Projects into Workspace`).
2. `Project > Build Configurations > Set Active > Debug` (или Release), `Project > Build Project`.
3. Результат в `Debug/` или `Release/`: `cp100fx_sharc.dxe` (для JTAG) и `cp100fx_sharc.ldr` (бинарный поток для SPI boot). `.ldr` делает post-build шаг:

   ```
   elfloader -proc ADSP-21489 -si-revision any -bspi -fbinary -HostWidth8 -o "cp100fx_sharc.ldr" "cp100fx_sharc.dxe"
   ```

Silicon revision выставлен в `any`; если известна ревизия кристалла, поменяйте её в `Properties > C/C++ Build > Settings > Processor` и в post-build команде.

Startup code и LDF (`system/startup_ldf/`) созданы add-in Startup Code/LDF по `system.svc`. Менять размещение памяти нужно через редактор `system.svc`, а не правкой `app.ldf`. Код, данные, стек, куча и DMA-буферы лежат только во внутренней памяти; SDRAM отключена (`use_sdram = false`), а `cp100fx_memory_guard.h` запрещает собрать проект с `CP100FX_USE_EXTERNAL_SDRAM` без проверенных таймингов.

### Формат `.ldr`

Для `BOOT_CFG = 001` выбран `-bspi`. Основание: первые 1540 байт такого `.ldr` (30 нулевых байт, затем kernel `489_spi.dxe`) совпадают байт в байт с `Pangaea_CP100FX_stereo.ldr` из `pangaea_cp100fx` (ветка `dev`), который STM32 уже грузит в серийной прошивке. Для сравнения: `-bspimaster` добавляет заголовок `0xA5` в начало потока, а в серийных `.ldr` его там нет. Если boot не пойдёт, сначала снимите осциллограммой MOSI/MISO/SCK/ADSP_CS и PA1, затем пробуйте `-bspimaster`. Скрипт STM32 `SHARC_StartupLoad()` менять не требуется.

Kernel по умолчанию (`SHARC\ldr\489_spi`) сам программирует PLL и SDRAM-контроллер под EZ-KIT; серийный `.ldr` использует тот же kernel.

## Как устроен код

| Файл | Назначение |
| --- | --- |
| `cp100fx_app.c` | `main()`: startup-потока presets, runtime-цикл, callback аудио-блока |
| `cp100fx_protocol.c` | Разбор потока STM32 (startup, параметры, IR) |
| `cp100fx_audio.c` | Q1.23, master и expression volume (модули 19 и 21) |
| `cp100fx_platform.c` | Реализация `cp100fx_platform.h` для приложения |
| `cp100fx_spi_slave.c` | SPIA slave, 16 бит, MSB first, mode 3; пара слов принимается SPI DMA |
| `cp100fx_audio_hw.c` | PCG (MCLK/BICK/LRCK), SPORT3 RX + SPORT0 TX, I2S slave, цепочка DMA из двух TCB, прерывание SPORT3 |
| `cp100fx_sru_*.c` | Маршруты SRU: SPIA на DPI_P01..P04, ready на DAI_P07, данные и такты кодека |
| `cp100fx_config.h` | Параметры платы и допущения bring-up, переопределяются через `-D` |

Порядок запуска:

1. `cp100fx_platform_init_safe()`: ready (DAI_P07) в высоком уровне, SPIA slave, маршруты, PCG — MCLK, BICK и LRCK уже идут, пока STM32 поднимает кодек.
2. Приём startup-потока presets: перед каждой парой слов SHARC взводит приём и дает импульс низкого уровня на DAI_P07.
3. `cp100fx_platform_start_audio_dma()`: SPORT и DMA. Выход молчит, пока master volume равен 0.
4. Runtime-цикл: параметры (module 19 — master, 21 — expression) и IR-пакеты.

Аудио-обработка идёт в прерывании SPORT3 блоками по `CP100FX_AUDIO_BLOCK_FRAMES` (32 кадра; 655.36 мкс для DEV_BOARD и около 667 мкс для 48 kHz MONO/STEREO), задержка около двух блоков.

Для отладки: структура `cp100fx_stats` (`spi_pairs`, `spi_timeouts`, `audio_blocks`) показывает, что SPI-пары приходят, а DMA-блоки обрабатываются. Если `main()` вернул 1…4, прошивка остановилась (1 — init, 2 — startup SPI, 3 — SSEL, 4 — аудио/прерывание).

## Допущения, не проверенные на железе

Проверьте их в этом порядке, каждое — измерением:

1. **Тактирование ядра.** Код не трогает PLL. Загрузка по SPI использует PLL из kernel, JTAG-запуск — значение по `CLK_CFG`. Частота ядра используется только как нижняя граница для времени ready-импульса.
2. **DEV_BOARD clock plan.** Схема PN_EB_V1A показывает 25 MHz CLKIN. PCG divisors 1/8/512 дают MCLK=25 MHz на DAI_P08, BICK=3.125 MHz на DAI_P06 и LRCK=48.828125 kHz на DAI_P09. Для MCLK кодека требуется перемычка XP2 pin 30 (MCLKI) ↔ pin 43 (DAI_P08).
3. **MONO/STEREO legacy clock plan.** Текущая firmware-конфигурация сохраняет 24.576 MHz CLKIN, MCLK=24.576 MHz на DAI_P08, BICK=3.072 MHz на DAI_P05 и LRCK=48 kHz на DAI_P09. Схемы серийных плат в этой задаче не предоставлены; считать этот map firmware reference, а не новой схемной проверкой. Интерпретацию AK4621 register 02h и фактическую частоту LRCK сверять с datasheet/измерением.
4. **Фаза LRCK относительно BICK** (`CP100FX_PCG_LRCK_PHASE`, по умолчанию половина периода BICK). Если звук сдвинут на бит или шумит, меняйте значение.
5. **Кто ведёт LRCK.** SHARC ведёт MCLK, BICK и LRCK. Это верно, только если AK4621 остаётся в slave-режиме (STM32 его в master не переводит). Если измерение покажет, что LRCK ведёт кодек, поставьте `CP100FX_DRIVE_LRCK=0`.
6. **Формат SPORT:** I2S, 24 бита, левый канал первым, `CKRE` (фронт по стандарту I2S), RX с расширением знака. Значения `OPMODE`, `CKRE`, `L_FIRST`, `SLEN24` стоят в `cp100fx_audio_hw.c`. Порядок каналов на выходе сохраняется, но если звук искажён — проверяйте именно их.
7. **Формат слов в DMA:** RX как знаковое 24-битное в младших битах слова, TX — 24 младших бита.
8. **SPI DMA и мимикрия стенда.** Приём пары по `SPIDMAC/IISPI/CSPI`, как в kernel `489_spi.asm`; готовность определяется по значению-метке в буфере. SSEL читается из `DPI_PIN_STAT` (бит DPI_P01, низкий уровень = выбран).
9. **Ready-импульс.** Низкий уровень длится `CP100FX_READY_PULSE_LOOPS` итераций (около 1 мкс). Проверьте логическим анализатором, что STM32 видит спад на PC15 (DEV_BOARD) или PB9 (MONO/STEREO) перед каждой парой слов.
10. **Конфликт на ADSP_CS.** STM32 держит ADSP_CS как push-pull high (`HW_GpioInit()`): PB14 на DEV_BOARD, PA1 на MONO/STEREO. Если boot ROM использует DPI_P01 как выход SSEL, возможен конфликт. Проверить до первой загрузки по SPI.
11. **SDRAM** не инициализируется.

Две детали, которые вы заметите на стенде. Деление на 127 в `cp100fx_audio.c` программное и занимает десятки тактов на выборку; нагрузка на ядро небольшая, но если она станет важной, замените деление умножением на обратную величину. А `main()` при любой ошибке завершается: сначала смотрите `cp100fx_stats` и код возврата.

## Поэтапная проверка

1. **Проходной звук, без STM32 и SPI (текущий режим).** `CP100FX_STANDALONE_BRINGUP` в `cp100fx_config.h` равен 1 по умолчанию. `main()` не ждёт startup-потока и не опрашивает SPI, цикл пустой, DMA запускается, master volume `CP100FX_BRINGUP_MASTER_VOLUME` (32 из 127). Проверка: MCLK/BICK/LRCK осциллографом, сигнал со входа кодека на выходе. Снизьте уровень на входе и держите безопасный аналоговый выход.
2. **SPI-режим (отложен).** Установите `CP100FX_STANDALONE_BRINGUP` в 0. Логический анализатор на PB9, ADSP_CS, SPI2 SCK/MOSI. `cp100fx_stats.spi_pairs` растёт, `spi_timeouts` равен 0.
3. **SPI Master Boot (отложен).** Загрузите `.ldr` штатным путём STM32; снимите MOSI/MISO/SCK/ADSP_CS/RESET.
4. Эффекты, SDRAM — только после этого.

## Host-тесты

Логика звука и протокола проверяется на ПК (Git Bash и host-компилятор C), без CCES:

```sh
cc -std=c99 -Wall -Wextra -Werror -pedantic \
  sharc-cces/source/cp100fx_audio.c sharc-cces/tests/test_cp100fx_audio.c -o /tmp/cp100fx-audio-test
cc -std=c99 -Wall -Wextra -Werror -pedantic \
  sharc-cces/source/cp100fx_audio.c sharc-cces/source/cp100fx_protocol.c \
  sharc-cces/tests/test_cp100fx_protocol.c -o /tmp/cp100fx-protocol-test
```

Эти тесты не заменяют сборку cc21k и проверку на плате.

## Что менялось в исходных файлах scaffold

- `cp100fx_sru_spi_routes.c`: `DPI_LOW` не существует в `sru21489.h`, заменено на `LOW`; без этого файл не компилировался.
- `cp100fx_sru_data_routes.c`: добавлены маршруты тактов PCG, ready выставляется в high до включения выхода (не даёт ложный фронт на PC15/ PB9), ready-импульс получил ширину.
- `cp100fx_platform.h`: добавлены `cp100fx_stats` и прототип `cp100fx_audio_dma_callback`.
- `cp100fx_app.c`: режим `CP100FX_STANDALONE_BRINGUP` для стенда.
