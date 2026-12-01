# Создание проекта CP100FX для CrossCore Embedded Studio

## Результат и ограничение

Готовый CCES-проект лежит в `sharc-cces/` (см. `sharc-cces/README.md`): он открывается в CCES 2.12.1, собирается в `.dxe` и `.ldr` для ADSP-21489 (Debug и Release, 0 предупреждений), но **не проверен на железе**. Платформенный слой (SPIA slave, ready, PCG, SPORT/DMA) реализован, подробности и список непроверенных допущений — в `sharc-cces/README.md`. Ниже описаны исходная схема работы и ограничения, которые остаются в силе, пока нет измерений на плате.

Исходные файлы проекта:

- `sharc-cces/source/cp100fx_app.c` — entry point, startup/runtime pair pumping, audio DMA callback hook;
- `sharc-cces/source/cp100fx_audio.h`, `cp100fx_audio.c` — master/expression volume state and 24-bit sample scaling;
- `sharc-cces/source/cp100fx_protocol.h`, `cp100fx_protocol.c` — STM32 startup preset stream and runtime bulk/parameter state machines;
- `sharc-cces/source/cp100fx_sru_data_routes.h`, `cp100fx_sru_data_routes.c` — DAI_P10→SPORT3 RX, SPORT0 TX→DAI_P20, маршруты аудио-клоков PCG→DAI_P05/P08/P09 и SPORT, DAI_P07 ready;
- `sharc-cces/source/cp100fx_sru_spi_routes.h`, `cp100fx_sru_spi_routes.c` — runtime SPIA SRU2 mapping matching the four SPI nets in Rev. 3A;
- `sharc-cces/source/cp100fx_spi_slave.h`, `cp100fx_spi_slave.c` — SPIA slave, приём пары 16-битных слов по SPI DMA;
- `sharc-cces/source/cp100fx_audio_hw.h`, `cp100fx_audio_hw.c` — PCG, SPORT3 RX / SPORT0 TX (I2S slave), chained ping-pong DMA, прерывание блока;
- `sharc-cces/source/cp100fx_platform.h`, `cp100fx_platform.c` — контракт и реализация платформенных функций для `cp100fx_app.c`;
- `sharc-cces/source/cp100fx_config.h` — параметры платы и допущения bring-up;
- `sharc-cces/source/cp100fx_memory_guard.h` — compile-time guard against opting into unverified SDRAM;
- `sharc-cces/tests/test_cp100fx_audio.c`, `test_cp100fx_protocol.c` — host regression tests (не входят в сборку CCES).

Host-portable logic, SRU-маршруты и платформенный слой собираются `cc21k`. Что именно **не подтверждено** (частоты, формат I2S, SPI DMA, ready-импульс, boot): см. список в `sharc-cces/README.md`. Старый текст ниже описывает прежнее состояние scaffold, где `cp100fx_platform.h` не имел реализации.

## cc21k ABI note

The ADSP-21489 is a word-addressed legacy SHARC. ADI's [cc21k support answer](https://ez.analog.com/dsp/sharc-processors/f/q-a/118470/error-using-stdint-h-types) states that the smallest addressable unit is 32 bits for this family; exact-width `int8_t` and `uint16_t` are unavailable, and a build may fail at `uint8_t` in `stdint.h`. Do not copy the STM32's `uint8_t`/`uint16_t` declarations into SHARC files or cast byte arrays as if they were byte-addressed. The SHARC core source uses 32-bit `int`/`unsigned int` containers and masks SPI words with `0xffff`; the `UINT_MAX`/`INT_MAX` guard checks the expected 32-bit container. CCES device/driver headers must supply the actual SPI/SPORT register types. Host tests use the host ABI and do not establish cc21k layout or linker ABI.

## Что подтверждено и что пока неизвестно

Подтверждено схемой Rev. 3A и просмотренной документацией:

- целевой процессор — ADSP-21489 в 176-lead LQFP_EP;
- BOOT_CFG[2:0] на схеме = `001`, SPI Master Boot; SPI2 STM32 в boot сконфигурирован как slave. Эти master/slave роли электрически дополняют друг друга;
- AK4621 `MCLKI` подключён к DAI_P08, `BICK` к DAI_P05, `LRCK` к DAI_P09, `SDTO` к DAI_P10, `SDTI` к DAI_P20;
- AK4621: BICK — вход, LRCK — вход/выход. По коду STM32 I2S работает slave, поэтому нельзя считать STM32 источником аудиотактов;
- внешняя SDRAM на схеме — MT48LC16M16, 16M × 16; точный суффикс/скоростной grade и timing отсутствуют.

Пока нельзя утверждать:

- что именно DPI_P01 управляет SPI Master Boot SSEL и что STM32 PA1 может безопасно оставаться push-pull high во время boot;
- что текущие `Pangaea_CP100FX_*.ldr` совместимы с SPI Master Boot. `SHARC_StartupLoad()` только предварительно пишет нули и `.ldr` в TX FIFO STM32 SPI-slave; code не показывает чтение master command/address, обработку `0xA5` или синхронизацию response bytes;
- реальную частоту CLKIN/CCLK, частоту LRCK/BICK, конкретную SPORT и SRU route, frame polarity/slot width;
- параметры инициализации SDRAM и адресную карту external-memory сегментов.

Не меняйте BOOT_CFG, не размещайте код/данные в SDRAM и не загружайте текущие `.ldr` на плату как проверенно совместимые, пока соответствующие пункты не сверены с HRM, CCES output settings и измеренной осциллограммой.

## Исходник аудиоядра и STM32 volume API

`cp100fx_audio.c` принимает RX и TX arrays отдельно; все audio samples должны быть right-aligned signed 24-bit Q1.23. `cp100fx_process_block()` применяет отдельные коэффициенты master и expression volume, каждый 0…127. Стартует с master=0 (mute), expression=127 (neutral); effective linear gain — `master * expression / 127`, с округлением. Это **новая явно выбранная семантика**, не восстановление старого SHARC transfer curve.

STM32-код (`module_parameter.h`, `adc.cc`, `accessors/master_setters.cc`, `periphery/sharc.cc`) задаёт:

- `DSP_ADDRESS_MASTER = 19`, `DSP_ADDRESS_MASTER_VOLUME_CONTROL = 21`;
- сериализация `DSP_SendParameter(module, parameter, value)` — первое 16-битное слово `parameter | (value << 8)`, второе слово — `module`;
- master-volume UI передаёт `module=19`, `parameter=volume`, `value=0`;
- expression volume передаёт `module=21`, `parameter=adc_bu2` (0…127), `value=0`.

Модуль принимает эти два известных случая и использует нижний байт первого слова как уровень 0…127, верхний байт должен быть нулём. Module 19 обновляет **master**; module 21 обновляет отдельное **expression** state. STM32 отправляет 127 для module 21 при выключении сохранения expression level, поэтому это возвращает expression multiplier к unity, не меняя сохранённый master. Неизвестные module IDs и ненулевой верхний байт отклоняются. На железе вызывайте `cp100fx_handle_parameter()` **после** того, как board-specific SPI slave handler получил обе 16-bit words текущей транзакции. Старый SHARC semantic curve неизвестен; multiply/127 — новая простая интерпретация.

Startup/runtime protocol parser вызывает volume handler только для module 19/21. Другие parameter modules игнорируются, поскольку эффекты пока не реализованы. Приём `DSP_SendPrimaryData`/`DSP_SendCab2Data` не хранит IR samples: parser считает и потребляет нужное количество пар, чтобы STM32 не застрял во время начальной загрузки presets или runtime IR download. Сам parser не формирует ready; импульс перед каждой парой должен выдавать ещё не реализованный platform driver.

### Точно наблюдаемые STM32 SPI packets

`sharc.cc` показывает 16-bit master words после перевода SPI2 в runtime. Одна команда `DSP_SendParameter()` — пара `(parameter | value<<8, module)` под одним PA1-low interval; до неё STM32 ожидает одно падение PB9. `SHARC_LoadAllData()` держит PA1 low на всём preload: для каждого существующего preset идут header `(i,i)`, 4096 primary IR sample pairs, 4096 secondary IR sample pairs и 512 module-byte pairs, затем конечный `(100,100)`. До каждой пары STM32 ждёт falling edge PB9. Всего на payload одного preset — 8704 pairs (8192 IR + 512 module bytes), кроме одного header pair. Пропущенные preset slots не имеют пакетов.

В стерео runtime primary packet: `(preset, DSP_ADDRESS_CAB_DATA_PRIMARY=2)`, 4096 IR pairs, затем 512 module-data pairs `(0, byte)`; secondary: `(preset, DSP_ADDRESS_CAB_DATA_SECONDARY=18)`, 4096 IR pairs. При `null` cab в `DSP_SendPrimaryData()` первый коэффициент IR равен `0x7fffff00`, остальные — нули; поэтому `eraseCab1()` не передаёт полностью нулевой IR. `eraseCab2()` с `nullptr` packet не отправляет. Границы bulk packet — CS: PA1 остаётся низким на всё bulk; parameter commands имеют одну пару на один CS transaction.

Стартовый startup parser ожидает для каждого валидного preset один header pair, затем 8704 payload pairs и после цикла `(100,100)`; IR/module payloads сейчас потребляются и отбрасываются, но не теряются pacing/packet boundary. Runtime parser различает parameter pair и primary/secondary packet, считает 4608/4096 subsequent pairs для стерео packet соответственно и отвергает неполный bulk transaction. Тесты прогоняют эти длины.

`cp100fx_platform_ready_receive_spi_pair()` обязан загрузить два zero words в TX FIFO и arm-ить RX на две 16-bit words **до** PB9 falling edge: STM32 начинает clocking сразу после edge. В текущем коде STM32 используется full-duplex SPI, но MISO не читается. `cp100fx_sru_data_routes.c` конфигурирует P07 как GPIO output с idle-high и делает low/high edge; направление подтверждается схемой, а общий SRU GPIO output pattern — ADI EngineerZone DAI GPIO example. Pulse width нужно проверить на стенде.

`cp100fx_sru_spi_routes.c` реализует SRU2 направление runtime SPIA slave: DPI_P02→SPI MOSI input, SPI MISO output→DPI_P03, DPI_P04→SPI clock input, DPI_P01→SPI data-select input; только MISO output buffer включён. Это настраивает **pin routes**, не SPIA mode/control/DMA. Схема задаёт эти nets, а имена `SPI_*`, `SPI_DS_I`, `SPI_MISO_PBEN_O`/DPI SRU2 patterns согласуются с именами в ADI CCES SPI example. Полная сборка CCES для этих исходников пока не подтверждена. Runtime PA1 is an SPIA slave-select input in this SRU route; the separate, still unresolved issue is which pin/route the ROM drives for SPI Master Boot SSEL. STM32 currently sets PA1 push-pull high during GPIO init, so contention remains possible if the boot ROM drives this same net.

Перед запуском startup parser SPI slave driver должен принимать пары под CS и выдавать ready перед каждой парой. Сам parser готовность не сигнализирует. На штатном boot path с `BOOT_CFG=001` аппаратная SPI Master Boot ROM управляет чтением `.ldr` ещё до запуска `main()`; эти runtime `SPIA` routes не исправляют startup loader/STM32 response и не исключают PA1 contention.

## What the public ADI material does and does not settle

The ADSP-214xx HRM is the primary source for SPI control/status and DMA registers (SPI chapter 16), SPORT control, DMA routing (SPORT chapter 10 / DMA chapter 3), DAI/SRU pin-buffer semantics, PCG registers, and 2148x SDRAM controller registers (external-port chapter 4). ADI's published SPI example says it demonstrates SPI master transmit and slave receive with DMA; its documented pin links and the HRM support a runtime SPIA slave route. The published SPORT example confirms SPORT0 TX and SPORT3 RX on ADSP-21489 but is a TDM/PCG example, not a verified 24-bit I2S setup for this codec.

Those references support the pin-route fragments and the architecture used here. They do **not** select a safe CP100FX clock/slot plan, prove the `.ldr` responder works, or specify SDRAM timing for the unmarked `MT48LC16M16` variant on this board. The source scaffold still requires the low-level SPIA driver/control-register setup and SPORT/DMA descriptor initialization. Implement these against the cited HRM and the headers/examples installed with CCES, then compile with the selected `cc21k`.

### Обязательная адаптация аудиобуфера

AK4621 выдаёт 24-bit two's-complement I2S, но выбранный SPORT/DMA slot может иметь 24- или 32-bit packing и данные могут быть выровнены по-разному. До вызова `cp100fx_process_block()` преобразуйте каждый RX sample в signed 24-bit right-aligned формат; перед TX восстановите упаковку, требуемую настроенным SPORT. Если данные придут 24-bit right-aligned, для sign-extension используйте `cp100fx_sign_extend_24()`. Для left-aligned 32-bit DMA words сначала примените проверенный с тестовым тоном shift. Не отправляйте сырые `int32_t` этого API в DMA без такого преобразования.

## Шаги создания CCES проекта

1. Установите совместимую версию CrossCore Embedded Studio и SHARC processor support/BSP, затем откройте `File > New > CrossCore Project`.
2. Выберите C project/application для `ADSP-21489` и фактическую ревизию silicon. Добавьте Startup Code/LDF add-in, если он доступен для выбранной версии. Создайте проект с code/data во **внутренней памяти** и сначала без external SDRAM. Не выбирайте аналогичный EZ-KIT как подтверждённую модель платы.
3. Скопируйте все `sharc-cces/source/*.c`/`*.h` в application. Оба `cp100fx_sru_*_routes.c` требуют стандартные ADI `<def21489.h>` и `<sru.h>`. `cp100fx_app.c` требует реализацию функций из `cp100fx_platform.h`; без неё финальная link intentionally невозможна.
4. Сгенерируйте обычный CCES C runtime/startup. Добавьте `cp100fx_app.c` как entry point только после реализации platform hooks: safe init, startup SPI slave receive, ready pulse, SSEL state, audio DMA. Audio volume initially mute; expression multiplier starts unity.
5. Откройте `system.svc`/Pin Multiplexing add-in. `cp100fx_sru_data_routes.c` реализует DAI_P10→SPORT3_DA_I and SPORT0_DA_O→DAI_P20 plus output-enable. `cp100fx_sru_spi_routes.c` maps runtime SPIA to P01…P04. DAI_P07 ready output is high-idle, low edge; verify pin-input-enable and PBEN settings from ADI HRM/examples in the selected CCES release before calling these functions.
6. Implement SPIA slave control, RX re-arm and CS observation using installed `def21489.h`/HRM and a supported CCES mechanism. Configure runtime 16-bit, MSB-first, CPOL=1/CPHA=2 (mode 3) only after matching STM32. Buffer two received words before each ready edge. The parser treats module-19 and module-21 pairs separately and drains each exact startup/IR bulk length.
7. SPORT/DMA board adapter uses the audio callback in `cp100fx_app.c`; provide RX/TX buffers in internal SRAM, unpack codec slots to signed right-aligned 24-bit samples, and repack TX slots. SPORT3 RX and SPORT0 TX are an example-aligned candidate, not an asserted final peripheral mapping. Add required SPORT register/API setup, DMA descriptors, ISR/half-buffer ownership, and error handling from the installed ADI example/package.
8. Configure DAI P05/BICK, P09/LRCK and P08/MCLK only after measuring/deciding one clock owner. The AK4621 datasheet says BICK is an input and LRCK is I/O; STM32 I2S is configured slave. Frequencies, PCG divider, SPORT clock mode, LRCK source and slot framing remain a board bring-up task.
9. Compile with the selected CCES compiler and generated LDF, inspect the map, and keep code/data in on-chip SRAM. Set `CP100FX_USE_EXTERNAL_SDRAM` only after defining `CP100FX_SDRAM_TIMING_VERIFIED`; otherwise the source emits `#error`. For `.ldr`, use the SPI Master Boot kernel/header/format for BOOT_CFG=001, but first resolve the master-boot/STM32 response and PA1/SSEL contention with a measured waveform.
10. Add SDRAM startup and external linker sections only after identifying the full MT48LC16M16 part/timing grade, matching its datasheet to ADSP-214xx HRM, and passing a JTAG memory test.

### Что требуется выяснить для полного проекта

- точный boot SSEL output mapping, state of PA1 while STM32 holds it high, and whether SPIA runtime pin route at P01 matches the target's hardware select electrical requirements;
- что STM32 SPI2 получает в master boot: read opcode/address, dummy clocks, header/first byte and exact byte alignment; проверить возможности SPI2 slave/DMA, поскольку текущий `SHARC_StartupLoad()` только пишет в SPI TX register;
- полный ID и timing grade MT48LC16M16, корректные SDRAM startup/controller parameters;
- существующий старый CCES `.dxe/.ldf` или подтверждённая конфигурация SPORT/SRU/audio clocks; точная sample rate и I2S slot alignment;
- подтвердить на AK4621 bus analyzer, что STM32 `CODEC_Start()` действительно переводит ADC/DAC в ожидаемый reset/clock/mute state до запуска SHARC audio clocks.

## Проверки исходника

Host-side smoke/unit tests:

```sh
cc -std=c99 -Wall -Wextra -Werror -pedantic \
  sharc-cces/source/cp100fx_audio.c \
  sharc-cces/tests/test_cp100fx_audio.c \
  -o /tmp/cp100fx-audio-test
/tmp/cp100fx-audio-test
cc -std=c99 -Wall -Wextra -Werror -pedantic \
  sharc-cces/source/cp100fx_audio.c \
  sharc-cces/source/cp100fx_protocol.c \
  sharc-cces/tests/test_cp100fx_protocol.c \
  -o /tmp/cp100fx-protocol-test
/tmp/cp100fx-protocol-test
```

Тесты проверяют 24-bit sign extension, независимые master/expression volume (в том числе `expression=127` не меняет master), mute/unity/half-scale, clipping, startup preset headers/data count/end marker, runtime primary/secondary burst lengths и truncated burst handling. Они не заменяют CCES compile, platform driver, board boot, SPI waveform или audio hardware validation.

## Рекомендуемая последовательность аппаратной проверки

1. JTAG: пустой CCES application из внутренней памяти, safe GPIO heartbeat.
2. Снять BOOT_CFG, RESET, SCK/MOSI/MISO/ADSP_CS waveform при master boot; проверить, обслуживает ли STM32 slave именно read/header sequence; пока этого нет, не полагаться на встроенные `.ldr`.
3. После загрузки по JTAG проверить отдельный runtime SPI slave exchange с STM32: сначала сделать volume=0, затем передать 127 и прочитать/осциллографировать analog output.
4. Без DMA проверить clock ownership/частоты, codec `SDTO`, затем SDTO→SPORT3 RX→volume callback→SPORT0 TX→SDTI. Контролировать clipping и analog mute.
5. Только после стабильного pass-through добавить DMA ping-pong; затем SDRAM bring-up отдельным memory test.

Первичные материалы и примеры:

- [ADSP-214xx HRM Rev. 1.1](https://www.analog.com/media/en/dsp-documentation/processor-manuals/adsp-214xx_hwr_rev1.1.pdf?isDownload=true) и [SHARC cc21k/CCES compiler manual](https://www.analog.com/media/en/dsp-documentation/software-manuals/cces-SharcCompiler-manual.pdf). ADI support подтверждает отсутствие exact `uint8_t`/`uint16_t` для word-addressed legacy SHARC; source поэтому использует 32-bit `int` containers и маски.
- [ADI EE-243 Expert DAI](https://www.analog.com/media/en/technical-documentation/application-notes/EE243_rev7.pdf?isDownload=true) и [ADI DAI GPIO example](https://ez.analog.com/dsp/sharc-processors/a/documents/DO26061/how-to-configure-dai-pins-as-gpio): SRU pin-buffer semantics и GPIO output setup.
- [ADI ADSP-21489 SPI example](https://ez.analog.com/dsp/sharc-processors/a/documents/DO26014/faq-adsp-21489-spi-example-code) and [SPORT/TDM example](https://ez.analog.com/dsp/sharc-processors/a/documents/DO26052/adsp-21489-sport-example-for-tdm-mode): published CCES examples. The SPORT example uses SPORT0 TX and SPORT3 RX but TDM/PCG, not this board's final I2S clock plan. Use the matching installed CCES Example Browser/BSP example to finish and compile the platform layer.
- [AK4621 datasheet](https://www.akm.com/content/dam/documents/products/audio/audio-codec/ak4621ef/ak4621ef-en-datasheet.pdf), [ADI SHARC manuals index](https://www.analog.com/en/lp/001/sharc-manuals.html), [ADSP-21489 product page](https://www.analog.com/en/products/adsp-21489.html).

CCES menu labels can differ by release; use the installed release's Help and Example Browser for SHARC SPORT/DAI/SPI and Startup Code/LDF add-ins.
