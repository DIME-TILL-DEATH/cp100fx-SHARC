# CP100FX Rev. 3A: SHARC, codec и руководство для прошивки DSP

> **Статус:** базовый аудиотракт DEV_BOARD PN_EB_V1A проверен владельцем: после запуска SHARC из CCES в standalone-режиме слышен сигнал на выходе наушников. Folded A2-Full подтверждён в реальном аудио; следующий этап — передача/активация NAM от STM32. [Текущий статус](nam/audio-isr.md), [SDRAM](nam/production-memory.md). Ниже сохраняются схемные сведения и аппаратные ограничения; не трактуйте старые вопросы bring-up как текущие задачи.
> STM32 reference: [pangaea_cp100fx/dev](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/tree/dev); особенно [main.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/main.cc), [sharc.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/periphery/sharc.cc), [gpio.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/periphery/gpio.cc) и [codec.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/periphery/codec.cc).


Документ предназначен для разработки новой прошивки ADSP-21489 в CrossCore Embedded Studio (CCES). Он сводит сведения из схемы `PN_FXS_V3A-circuit.PDF`, прошивки STM32 и документации производителей. Схема имеет обозначение **Pangaea CP-100FX Stereo**, Rev. **3A**, дата **02.09.2024**, три листа.
> **Важное уточнение по загрузке:** на схеме уровни `BOOT_CFG[2:0]` соответствуют `001`, то есть по Table 10 ADSP-21489 это **SPI Master Boot**. В этом режиме SHARC — SPI master, а внешний источник boot stream должен быть SPI slave; код STM32 действительно настраивает SPI2 как slave при загрузке. Сочетание ролей само по себе корректно и не требует переключать SHARC в SPI Slave Boot. Однако совместимость конкретной последовательности STM32, CS/SS и встроенных `.ldr` с протоколом master boot пока не подтверждена; ниже перечислены измеримые вопросы.

## Как читать документ

- **Схема** — электрическая связь, видимая на Rev. 3A; 
- **Код STM32** — поведение исходников `DIME-TILL-DEATH/pangaea_cp100fx`, ветка `dev`, проверенный checkout `f5b4ab0`.
- **Документация ADI/AKM/ST** — требования и функции микросхем; это не подтверждение, что плата или код настроены именно так.
- **Проверить** — факт нельзя определить только по схеме и имеющемуся коду; необходимы измерения или согласование с разработчиком платы.

## Архитектура

```mermaid
flowchart LR
    In["Входы L/R и AUX"] --> AnalogIn["Аналоговые предусилители"]
    AnalogIn --> CodecADC["AK4621 ADC"]
    CodecADC -->|SDTO| DAI["ADSP-21489 DAI / SRU"]
    DAI --> SPORT_RX["SPORT RX + DMA"]
    SPORT_RX --> DSP["Обработка аудио в SHARC"]
    DSP --> SPORT_TX["SPORT TX + DMA"]
    SPORT_TX --> DAI
    DAI -->|SDTI| CodecDAC["AK4621 DAC"]
    CodecDAC --> AnalogOut["Выходные каскады, наушники, выходы"]
    STM32["STM32F405"] -->|SPI2: boot и runtime| DSP
    STM32 -->|SPI2: управление регистром| CodecADC
    DSP -->|DAI_P7, handshake| STM32
```

Физические аудиолинии подключены к выводам DAI SHARC, а не напрямую к выводам SPORT. В прошивке SHARC нужно настроить SRU-маршруты от DAI к выбранным SPORT, выбрать формат SPORT и передавать аудиоданные через DMA.

## Соединения по схеме

Номера выводов ниже относятся к компонентам, обозначенным на листе 1 схемы. Последовательные резисторные сборки RN10D–RN14D помечены значением `22` (22 Ω); фактическое наличие и номиналы на PCB следует сверить с BOM/платой.

### STM32F405 — ADSP-21489: reset, SPI и handshake

| Сеть / направление | STM32F405 | ADSP-21489 | Что подтверждено |
| --- | --- | --- | --- |
| `RESET_DSP` | PA0, вывод 14 | `RESET`, вывод 173 | Отдельная линия reset. Код STM32 держит PA0 низким при GPIO-инициализации, затем поднимает его при старте загрузки. Уровень «низкий» является состоянием reset для ADSP. |
| `ADSP_CS` | PA1, вывод 15 | DPI_P01, вывод 38 | В runtime PA1 — активный низкий GPIO-выбор, которым управляет STM32. При master boot выбранный SPI slave должен получать SS/CS от master; соответствие DPI_P01 функции boot SSEL и состояние PA1 в этот момент необходимо подтвердить. |
| `SPI2_CLK` | PB13 / SPI2_SCK, вывод 34 | DPI_P04, вывод 43 | SPI clock общей шины. В boot его генерирует SHARC master; в runtime — STM32 master. |
| `SPI2_MOSI` | PC3 / SPI2_MOSI, вывод 11 | DPI_P02, вывод 39 | Направление зависит от режима: boot SHARC → STM32, runtime STM32 → SHARC. Эта же линия подключена к CDTI кодека. |
| `SPI2_MISO` | PC2 / SPI2_MISO, вывод 10 | DPI_P03, вывод 40 | Направление зависит от режима: boot STM32 → SHARC, runtime SHARC → STM32. Код runtime STM32 не читает данные из SPI2. |
| feedback/ready | PB9, вывод 62; вход с подтяжкой вверх | DAI_P07, вывод 73 | Связь через RN10D. Код STM32 ожидает спад PB9 через EXTI9; в комментарии GPIO он назван `DSP feedback`. Имя и контракт ready/feedback не задаются одной схемой. |

SPI2 линии и `ADSP_CS` выведены также на J1D. Во время boot SHARC работает как SPI master, а STM32 — как SPI slave; после загрузки STM32 переключает SPI2 в master для runtime-обмена, а прошивка SHARC должна перейти к соответствующей runtime-роли slave. На схеме нет отдельного SPI-порта для кодека. SPI flash AT45DB321 подключена к отдельным сетям `F_SCK/F_MOSI/F_MISO` SPI1 STM32, а не к SPI boot линиям SHARC.

### SHARC — AK4621: тактирование и аудиоданные

| Сеть | Вывод AK4621 | Сторона SHARC на схеме | Направление относительно AK4621 |
| --- | --- | --- | --- |
| `MCLKI` | MCLK, 10 | DAI_P08, 94 через RN12D | Вход кодека. |
| `BCLK` | BICK, 12 | DAI_P05, 87 через RN11D | Вход кодека. |
| `LRCLK` | LRCK, 11 | DAI_P09, 88 через RN11D | Вход/выход кодека; фактический master должен быть выбран и измерен. |
| `SDTO` | SDTO, 13 | DAI_P10, 89 через RN11D | Выход ADC кодека → DAI SHARC. |
| `SDTI` | SDTI, 14 | DAI_P20, 92 через RN12D | DAI SHARC → вход DAC кодека. |
| `CODEC_CS` | CSN/DIF, 19 | STM32 PC7, вывод 38 | Выбор управляющего интерфейса кодека, отдельно от `ADSP_CS`. |
| `SPI2_CLK` | CCLK/CKS1, 18 | STM32 SPI2_SCK | Тактирование регистра управления. |
| `SPI2_MOSI` | CDTI/CKS0, 17 | STM32 SPI2_MOSI | Данные управления кодеком. |
| `CODEC_PDN` | PDN, 21 | STM32 PA10, вывод 43 | Низкий уровень удерживает кодек в power-down/reset; высокий выводит из него. |

По datasheet AK4621 MCLK и BICK — входы, LRCK — вход/выход. Следовательно, BICK на сети `BCLK` должен приходить в кодек от внешнего источника; единственный показанный цифровой кандидат — DAI SHARC на P05. Направление LRCK не определяется именем сети и должно быть подтверждено режимом кодека/маршрутом DAI. STM32 I2S в коде задан как slave и не является источником этих clocks. Фактические уровни и частоты всё равно нужно проверить на плате.

На схеме также есть отдельные I2S-связи STM32 к DAI через RN10D/RN11D:

| Сеть STM32 | STM32 | Вывод ADSP-21489 |
| --- | --- | --- |
| `I2S_CK` | PB3 / I2S3_CK, вывод 55 | DAI_P01, вывод 76 |
| `I2S_SD` | PB5 / I2S3_SD, вывод 57 | DAI_P13, вывод 74 |
| `I2S_EXT_SD` | PB4 / I2S3_ext_SD, вывод 56 | DAI_P19, вывод 75 |
| `I2S_WS` | PA15 / I2S3_WS, вывод 50 | DAI_P06, вывод 86 |

Это дополнительные линии между STM32 и DAI, а не замена `SDTO/SDTI` кодека. Их режимы/направления зависят от SRU и I2S-конфигурации; не включайте драйверы обоих процессоров на одну линию без проверки электрического направления.

### Аналоговый тракт и питание

- Лист 2: входные гнёзда `INPUT L/R` идут через аналоговые усилительные/фильтрующие каскады к дифференциальным `AINL+/−` и `AINR+/−` AK4621. `AUX` подключён к отдельным смесительным каскадам.
- AK4621 выдаёт дифференциальные `AOUTL+/−`, `AOUTR+/−`; лист 2 показывает последующие усилительные/фильтрующие каскады, выходы `STEREO OUTPUT`, `LEFT/RIGHT` и `PHONES`. Это аналоговые цепи, они не должны нагружаться цифровым уровнем или использоваться как линии logic.
- На листах 1/3 у AK4621 `AVDD` и `VREF` запитаны от `+A5V`; `DVDD` и `TVDD` — от `+3V3`. Сверить реальные напряжения и последовательность питания перед первым тестом.
- ADSP-21489 имеет отдельные `VDD_EXT` и `VDD_INT`; на схеме внешнее питание I/O обозначено `+3V3`, внутреннее ядро — `VDDINT`. Не подавать 3.3 V на выводы `VDD_INT`.
- Внешняя память SHARC — SDRAM MT48LC16M16, организация 16M × 16 = 256 Mbit = 32 MiB, подключена к внешнему порту/SDRAM-интерфейсу ADSP-21489 (на схеме указан 176-lead вариант). Она предназначена для профилей NAM, пресетов и крупных данных. В [конфигурации SDRAM](nam/production-memory.md) добавлены настройка контроллера и тест буфера загрузки N2P1 до запуска DMA. Требуется проверка на конкретной плате. Внутреннюю SRAM (~640 KiB) следует использовать для realtime-кода, DMA и горячих состояний.
- На листе 1 присутствуют 24.576 MHz кварц/резонатор и цепь вокруг `XTAL/CLKIN`; схема также задаёт `CLK_CFG0` низким уровнем и `CLK_CFG1` высоким. Это фиксирует входную частоту и strap, но само по себе не даёт безопасно вывести частоту ядра: таблицу PLL/ограничения следует брать из актуального datasheet и проверить частоту на реальном DSP.

## Управление AK4621 из STM32

Официальная карта регистра AK4621 описывает трёхпроводный интерфейс `CSN`, `CCLK`, `CDTI`: адрес микросхемы `10`, бит write, 5-битный адрес регистра и 8-битные данные, MSB first. Ровно 16 тактов CCLK при низком CSN; максимальная частота CCLK — 5 MHz. На плате CSN — PC7, CCLK — SPI2_SCK, CDTI — SPI2_MOSI.

Текущий `CODEC_Start()` поднимает `CODEC_PDN`, затем передаёт `0xA103`, `0xA381`, `0xA265`. По формату AK4621 эти слова соответствуют записям в регистры `01h`, `03h`, `02h`:

| Слово | Регистр / значение | Следствие по AK4621 |
| --- | --- | --- |
| `0xA103` | `01h = 03h` | `RSTAD=1`, `RSTDA=1`: ADC и DAC переведены в нормальный режим. |
| `0xA381` | `03h = 81h` | Установлен `SMUTE=1` (soft mute); также задан `DEM0=1`. |
| `0xA265` | `02h = 65h` | `DIF[2:0]=011` — 24-bit I2S; `CKS[1:0]=01`; `DFS[1:0]=01` — double-speed range 54–108 kHz. При `CMODE=0`, `CKS=01`, таблица AKM задаёт MCLK=256×fs. |

Из этой последовательности следуют проверки до написания audio firmware:

1. **Порядок настройки clock:** datasheet указывает, что `CMODE/CKS/DFS` меняются при `RSTAD=RSTDA=0` (AK4621 datasheet, p. 19). Текущий код сначала пишет `01h=03h`, устанавливая оба reset-бита в `1`, и только затем пишет `02h=65h`. Это выглядит несовместимым с условием записи clock control. Проверить осциллографом частоты и на известной плате — порядок/результат регистров.
2. **Soft mute:** `03h=81h` включает `SMUTE`. `CODEC_Unmute()` отправляет `0xA103`, то есть повторно пишет `01h=03h`, а не сбрасывает `SMUTE` в `03h`. В показанном коде нет записи `03h` с `SMUTE=0`; проверьте, не остаётся ли выход постоянно приглушённым. Не удалять mute до того, как аналоговый выход защищён от щелчков.
3. **Частота дискретизации:** `02h=65h` при действии clock-регистра означает double-speed. Если MCLK на `MCLKI` действительно равен 24.576 MHz, отношение 256× соответствует LRCK=96 kHz. Это условный расчёт по настройке, а не измеренный факт. STM32 задаёт `I2S_AudioFreq_48k`, но его I2S работает в режиме slave, поэтому это поле не доказывает фактический LRCK. Измерьте MCLK/BICK/LRCK и согласуйте частоту/слоты с DSP.
4. После подъёма PDN AK4621 требует 516 периодов LRCK для инициализации аналоговой части ADC; до этого `SDTO` ещё не является валидным аудиосигналом. Проверить, что clocks уже есть и прошёл интервал до использования входного потока.

`CODEC_Send()` использует общий SPI2 уже в 16-битном master, MSB-first режиме; опускает PC7 на одно слово, дожидается TXE/BSY, затем поднимает CS. `CODEC_Mute()`/`CODEC_Unmute()` — отдельные управляющие слова. Чтение регистров кодом STM32 не реализовано, поэтому подтвердить регистровое состояние только программным чтением нельзя.

## Загрузка SHARC и runtime-обмен

### Boot mode и SPI Master Boot transaction

На листе 1 ADSP-21489 изображён в 176-lead варианте с выводами BOOT_CFG0/1/2:

| Вывод | Сеть на схеме Rev. 3A | Логический уровень |
| --- | --- | --- |
| BOOT_CFG0, pin 7 | `+3V3` | 1 |
| BOOT_CFG1, pin 14 | GND | 0 |
| BOOT_CFG2, pin 106 | GND | 0 |

В порядке `BOOT_CFG[2:0]` это `001`. В datasheet ADSP-21489, Table 10 (176-lead package), `001` означает SPI Master Boot; для него SHARC сам является SPI master. Поэтому режим STM32 SPI2 slave электрически является ожидаемой противоположной ролью, а не причиной менять strap на `000`.

HRM Rev. 0.3, глава 23, разделы `SPI Port Booting`/`Master Boot Mode` (pp. 23-12–23-14), описывает отдельный boot path от SPI slave-boot path. В Master Boot SHARC генерирует SPI clock и инициирует чтение у выбранного внешнего SPI slave; slave должен отвечать на MISO. Раздел `Master Header Information` определяет протокольный заголовок, а раздел `SPI Boot Packing` и подразделы 32/16/8-bit packing (pp. 23-17–23-20) определяют упаковку loader stream. ADI EngineerZone поясняет этот протокол со ссылкой на HRM: master boot использует фиксированную 24-битную read-последовательность с `0xC0` в LSB-first формате, затем ожидает заголовочный байт `0xA5`; если заголовок не принят, boot прекращается. Для master boot CCES loader должен выдавать формат `SPI Master` с master-заголовком, а не формат `SPI Flash`, у которого этот заголовок отсутствует. См. также [ADI: SPI master bootloading](https://ez.analog.com/dsp/sharc-processors/f/q-a/63298/spi-master-bootloading).

Из этих сведений следует проверяемая модель работы:

1. После снятия reset SHARC — master: он задаёт SCK и выдаёт read command/address на MOSI; при чтении данные должны идти от внешнего slave по MISO.
2. Slave должен вернуть требуемый master-boot header `0xA5`, после чего предоставить boot stream в packing/bit-order, заданном HRM и выбранном CCES loader mode.
3. Мастерский SS/CS должен выбрать это устройство на время чтения. На схеме линия с именем `ADSP_CS` соединяет STM32 PA1 и SHARC DPI_P01. Нужно сверить по HRM/настройке DPI, является ли именно DPI_P01 boot SSEL output. Если да, SHARC будет управлять этой линией в boot, тогда как текущий `HW_GpioInit()` настраивает PA1 STM32 как push-pull output и держит его высоким. До измерения CS waveform нельзя исключать конфликт двух драйверов; при master boot PA1 может потребоваться перевести в input/high-impedance на время boot.
4. В SPI Master Boot clock source — сам SHARC. В HRM для SPI boot используется режим 3; STM32 задаёт CPOL=High, CPHA=2Edge, то есть соответствующий SPI mode 3. STM32 в slave mode использует 8-bit/LSB-first. Уточнить допустимые частоты/тайминги slave по STM32 RM и измерить SCK на плате: делитель `/2` в настройке STM32 не задаёт частоту, когда STM32 является slave.

Физическая топология схемы поэтому **совместима в принципе** с SHARC-master/STM32-slave: SHARC может генерировать clock и читать данные из STM32 по MISO. Но это не доказывает, что текущий startup-код и встроенные `.ldr` реализуют требуемый master-boot endpoint.

### Что делает текущий код STM32

Сверено по [`sharc.cc`](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/periphery/sharc.cc), [`gpio.cc`](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/periphery/gpio.cc) и [`main.cc`](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/main.cc):

1. PB9 настроен как input с pull-up; PB9 падающий фронт привязан к EXTI9. PA0 начинается низким (reset DSP); PA1 начинается высоким (runtime DSP CS deasserted).
2. В `main()` STM32 сначала вызывает `SHARC_SpiInit(SPI_SLAVE)` и `SHARC_StartupLoad()`, затем переводит SPI2 в `SPI_MASTER`; после этого запускаются codec и runtime preset-передачи. Это задаёт переход SPI-ролей MCU, но не переопределяет роль, выбранную BOOT_CFG у SHARC.
3. В boot SPI2 задаётся как full-duplex, 8 bit, **LSB first**, slave, CPOL=High, CPHA=2Edge. В runtime: 16 bit, **MSB first**, master, те же CPOL/CPHA. SCK в boot должен приходить от SHARC; `/2` STM32 не задаёт скорость в slave mode.
4. `SHARC_StartupLoad()` пишет нулевой кадр в STM32 SPI TX, поднимает PA0 (снимает reset), пишет ещё три нулевых кадра, затем по одному байту пишет выбранный встроенный `.ldr` в TX. Когда MCU — SPI slave, эти записи только подготавливают данные для внешних clocks; они сами не создают clock и не доказывают, что байты совпадают с фазой read command, адресом и ожиданием `0xA5`. В функции нет чтения MOSI/обработки command/address, явного управления внешним `ADSP_CS` или проверки boot acknowledgement. Требуется подтвердить, что постоянная выдача заранее подготовленных байтов поддерживает фактический master-boot protocol.
5. Во время runtime `SHARC_WaitForReady()` busy-wait до pending EXTI9, очищает флаг и продолжает. Он не имеет таймаута и не проверяет текущий уровень PB9. При зависании DSP/линии вызывающая операция тоже зависнет.
6. `DSP_SendParameter()` при опущенном `ADSP_CS` отправляет два 16-битных слова: `parameter | (value << 8)`, затем адрес модуля; дожидается TXE и освобождения BSY, поднимает CS.
7. Передача IR/preset использует блоки и handshake, как описано в [существующем документе](sharc-dsp.md). Для совместимости новая прошивка должна реализовать ожидаемое поведение ready на DAI_P7, но число/момент импульсов и полярность подтверждения нужно перепроверить логическим анализатором: прошивки SHARC в исходном репозитории нет.

STM32 хранит три готовых бинарных загрузчика в `src/application/`: [`Pangaea_CP100FX_stereo.ldr`](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/Pangaea_CP100FX_stereo.ldr), [`Pangaea_CP100FX_1.ldr`](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/Pangaea_CP100FX_1.ldr), [`Pangaea_CP100FX_1_duble_fir.ldr`](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/Pangaea_CP100FX_1_duble_fir.ldr). В проверенном checkout нет CCES-проекта, `.ldf` или `.dxe`, из которых можно было бы воспроизвести эти файлы. Read-only проверка всех трёх `.ldr`: первые 30 байт нулевые; первый ненулевой байт находится на offset 30, первое значение `0xA5` — на offset 7122. Это не похоже на master-format, начинающийся с `0xA5`, но точная выравнивающая роль четырёх dummy-байт в `SHARC_StartupLoad()` неизвестна. Поэтому нельзя объявить эти файлы несовместимыми только по префиксу, но нужно сопоставить ожидаемый ответный байт после read command с фактическим MISO waveform и форматом файла.

## Требования к новой прошивке SHARC

### DAI, SRU, SPORT и DMA

Подтверждённые аудио-сети AK4621: BCLK → DAI_P05, LRCLK → DAI_P09, MCLKI → DAI_P08, SDTO → DAI_P10, SDTI ← DAI_P20. Назначение внутренних SPORT и SRU не задаётся схемой. В CCES-проекте явно документировать и проверить маршруты:

1. Настроить источник аудиотактов и направление DAI-сигналов. Убедиться, что один источник управляет BCLK/LRCLK; сопоставить частоты и frame-sync polarity с AK4621 и I2S STM32.
2. Настроить DAI/SRU для передачи ADC `SDTO` в SPORT RX и SPORT TX к DAC `SDTI`; установить 24-bit I2S alignment, edge, полярность и длину слота по измеренным сигналам. Не считать 24-bit word автоматически 24-bit slot.
3. Запускать SPORT в непрерывном режиме с DMA ping-pong/circular буферами. Обрабатывать блок в освобождённой половине буфера, не читать/перезаписывать текущую DMA-половину.
4. Зафиксировать sample rate, количество каналов, число BICK на LRCK, расположение старших битов, знаковое представление (AK4621: 2’s complement, MSB-first) и тестовый бюджет обработки до реализации эффектов.
5. Сначала сделать bypass/pass-through и измерить latency, каналы, фазу и clipping; затем добавлять DSP. Исключить underrun/overrun и проверить поведение при старте и потере clock.

STM32-код настраивает SPI3/I2S3 как Philips I2S, 32-bit data, slave TX, без MCLK output; RX идёт через I2S3ext. DMA1 Stream2 читает в circular буфер `adc_data`, Stream7 передаёт `dac_data`; ISR обслуживает полубуфер/буфер, направляет один вход в tuner/индикатор и копирует левый вход в оба выхода. Это существующая вспомогательная MCU-обработка, не реализация SHARC audio engine. Сверить фактическое I2S pin sharing и clock master, чтобы не получить двух драйверов одной линии.

### SDRAM и memory map

Схема содержит MT48LC16M16 (256 Mbit) на внешнем порту ADSP-21489; datasheet ADSP указывает 5 Mbit внутренней SRAM для ADSP-21489. Это две разные области с разными ограничениями и форматами адресации. Перед размещением `.text`, коэффициентов, delay lines или audio buffers в SDRAM:

- настроить SDRAM controller, timing, refresh и внешние pin mux согласно HRM и документации точной микросхемы памяти;
- запускать соответствующий init code до первого обращения к внешним сегментам;
- определить внутренние/внешние области, типы PM/DM, stacks/heaps и DMA-доступ в LDF CCES; проверить адресные ограничения и аппаратный размер;
- сделать отдельный SDRAM memory test под JTAG до аудиотеста;
- не переносить карту памяти от EZ-KIT или другого ADSP-2148x: конфигурация платы и внешней памяти отличается.

Из одной схемы нельзя безопасно вывести адреса LDF или linker `WIDTH/START/END`; в текущем STM32-репозитории нет исходного LDF/CCES проекта.

### Совместимый `.ldr`

CCES создаёт `.ldr` из `.dxe` и сегментов, описанных в LDF; это boot stream, а не обязательно дамп `.dxe` байт-в-байт. Для схемного `BOOT_CFG=001` нужен **Master Boot** путь: SHARC генерирует SPI clock/команду, а STM32 или отдельная память отвечает как SPI slave. Не подменять его форматом Slave Boot только потому, что STM32 работает slave. Для проекта CP100FX необходимо:

1. В CCES выбрать точный процессор `ADSP-21489`, опцию **SPI Master** и соответствующий boot kernel/packing для этого silicon/CCES. Не выбирать `SPI Slave` или `SPI Flash`: режим Flash ориентирован на стандартный serial flash protocol, а Master Boot ожидает свой master-header/stream contract.
2. Сверить loader output format/width, packing, bit reversal и байт `0xA5` с HRM `Master Header Information` и разделами `SPI Boot Packing`. Проверить, в какой момент master boot ROM требует заголовок относительно 24-bit read command и что именно находится на MISO. Не считать, что любое `.ldr`, переданное без преобразования, является корректным slave response.
3. Сопоставить 8-bit LSB-first/CPOL=1/CPHA=2Edge STM32 SPI2 slave с требуемыми HRM mode/packing. Проверить master SCK частоту, CS setup/hold, время подготовки данных STM32 и то, что PA1 не борется с SSEL, если выбранный boot pinmux использует DPI_P01 как select output.
4. Сначала использовать минимальный Master Boot `.ldr` только для внутренней SRAM. Снять MOSI command/address, active CS, SCK, первый ответ MISO, header/boot blocks и reset timing; сверить ровно каждый байт со сгенерированным `.ldr`. Затем отдельно инициализировать и проверить SDRAM перед загрузкой внешних сегментов.
5. Три уже встроенных CP100FX `.ldr` не похожи на очевидный master stream header: все начинаются 30 нулевыми байтами, а `0xA5` находится на offset 7122. Это наблюдение по бинарям, не самостоятельное доказательство неправильного CCES режима — сначала определить точное выравнивание первых transfer-байтов, включая четыре нуля из `SHARC_StartupLoad()`. Зафиксировать hash файла, CCES version/options, LDF, linker map и измеренный MISO stream.

## План bring-up на стенде

1. **Зафиксировать ревизию.** Сверить маркировку PCB/микросхем и Rev. 3A; получить BOM и исходную CCES-прошивку, если доступны.
2. **Проверить питание и straps.** Измерить `+3V3`, `VDDINT`, `+A5V`, RESET и BOOT_CFG0/1/2 на ножках DSP. Сверить `001` с Table 10 и планировать тест именно SPI Master Boot; менять straps на `000` без другого подтверждённого требования не нужно.
3. **Проверить клоки и reset.** Осциллографом/частотомером проверить CLKIN/системный clock безопасным способом, длительность RESET и порядок отпускания reset. Не нагружать кристалл щупом с большой ёмкостью.
4. **Снять SPI Master Boot waveform.** Логический анализатор на SCK, MOSI, MISO, `ADSP_CS`, RESET_DSP и PB9. Определить pin, реально выполняющий SSEL, снять 24-bit command/address, зафиксировать MISO во время команды, первый ответный байт/проверку `0xA5`, затем начало `.ldr`. Убедиться, что STM32 PA1 не драйвит линию SS одновременно с SHARC.
5. **Загрузить минимальный внутренний тест через JTAG, затем проверить SPI Master Boot.** Использовать подтверждённый CCES output option `SPI Master`, наблюдать GPIO/handshake и фиксировать точку отказа. Сначала без SDRAM и без codec audio.
6. **Проверить SDRAM.** Инициализировать контроллер и выполнить walking-bit/address/data test во всём нужном диапазоне; проверить linker map и DMA access.
7. **Настроить codec.** Подтвердить PDN, serial-control waveform, последовательность reset/clock registers, `SMUTE`, MCLK/BICK/LRCK, частоту и slot width. После выхода из ADC reset отбросить минимум 516 LRCK циклов.
8. **Подать безопасный тестовый аудиосигнал.** Проверить ADC `SDTO`/SPORT RX, затем SHARC pass-through и SPORT TX/`SDTI`; использовать низкий уровень входа и muted/ограниченный аналоговый выход для защиты от щелчков и клиппинга.
9. **Проверить STM32 runtime protocol.** Снять PB9 edge/CS/SPI по параметрической и IR-транзакциям, сопоставить с новой прошивкой; затем проверить очередь задач, заполнение очереди, сброс DSP и повторный boot.
10. **Только после этого включать эффекты и полный аудиотракт.** Измерить latency, частоту прерываний/DMA, запас CPU, underrun/overrun и устойчивость при изменении частоты/сбросе.

## Источники и точные разделы

### Первичные источники производителей

1. **Схема `PN_FXS_V3A-circuit.PDF`**, лист 1 «Digital», лист 2 «Analog», лист 3 «Power», Rev. 3A от 02.09.2024. Файл передан отдельно и в репозитории не хранится.
2. **ADI, ADSP-21483/21486/21487/21488/21489 Data Sheet**, включая ADSP-21489, [PDF](https://www.analog.com/media/en/technical-documentation/data-sheets/ADSP-21483_21486_21487_21488_21489.pdf). Использовать Table 10 для boot mode 176-lead package, таблицы CLK_CFG/PLL и pin descriptions для DAI/DPI, external port/SDRAM и памяти. Проверять ревизию datasheet перед изготовлением платы.
3. **ADI, ADSP-214xx SHARC Processor Hardware Reference, Rev. 1.1**, [PDF](https://www.analog.com/media/en/dsp-documentation/processor-manuals/adsp-214xx_hwr_rev1.1.pdf?isDownload=true). Разделы DAI/SRU, SPORT, SPI, SDRAM/external port и boot. Для SPI boot важны `SPI Port Booting`, `Master Boot Mode`, `Master Header Information`, `Slave Boot Mode`, `SPI Boot Packing` и 32/16/8-bit packing. В Rev. 0.3 оглавление указывает `Master Boot Mode` p. 23-12, `Master Header Information` p. 23-14, `Slave Boot Mode` p. 23-15, `SPI Boot Packing` p. 23-17, 32/16/8-bit packing pp. 23-18–23-20; сверяйте нумерацию по используемой ревизии.
4. **ADI, SHARC Processor Programming Reference, Rev. 2.4**, [PDF](https://www.analog.com/media/en/dsp-documentation/processor-manuals/ADSP-2136x_2137x_214xx_pgr_rev2.4.pdf). Архитектура core, форматы и программирование SHARC; аппаратные режимы периферии следует брать из HRM для ADSP-214xx.
5. **ADI, CrossCore Embedded Studio 2.2.0 Loader and Utilities Manual, Rev. 1.6**, [PDF](https://www.analog.com/media/en/dsp-documentation/software-manuals/cces2-2-0_LoaderAndUtil_mn_rev1-6.pdf). Разделы о назначении `.ldr`, выходных форматах, `elfloader`, linker LDF, boot stream и loader settings. Версию руководства выбирать по установленному CCES.
6. **AKM, AK4621EF product page and datasheet**, [официальная страница](https://www.akm.com/us/en/products/audio/audio-codec/ak4621ef/) и [официальный datasheet PDF](https://www.akm.com/content/dam/documents/products/audio/audio-codec/ak4621ef/ak4621ef-en-datasheet.pdf). Ключевые места: p. 4 register map; p. 5 pin functions; pp. 19–22 clocks/audio formats; p. 26 soft mute; pp. 27–33 reset, serial control interface и значения control bits.
7. **ST, STM32F405/415 documentation**, [официальная страница документации](https://www.st.com/en/microcontrollers-microprocessors/stm32f405-415/documentation.html). Использовать datasheet и RM0090 для проверки pin alternate function, SPI/I2S clocking и DMA mapping; схема и код выше описывают используемую конфигурацию проекта.

### Код STM32 и вспомогательные материалы

- [`sharc.cc`](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/periphery/sharc.cc), [`gpio.cc`](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/periphery/gpio.cc), [`serial.cc`](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/periphery/serial.cc), [`codec.cc`](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/periphery/codec.cc), [`main.cc`](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/main.cc): фактические режимы STM32 SPI/I2S, reset/handshake, codec writes, загрузка `.ldr`.
- [`SPI master bootloading (ADI EngineerZone)`](https://ez.analog.com/dsp/sharc-processors/f/q-a/63298/spi-master-bootloading): пояснение ADI к HRM master-header/`0xA5` и master boot loader format.
- [`SPI booting (ADI EngineerZone)`](https://ez.analog.com/dsp/sharc-processors/f/q-a/62293/spi-booting): подтверждает SPI mode 3 для master boot со ссылкой на HRM p. 23-12.
- [`ADSP-21489 SPI slave boot example (ADI EngineerZone)`](https://ez.analog.com/dsp/sharc-processors/a/documents/DO26057/example-for-spi-slave-boot-mode-for-adsp-21489-using-cces): полезен для сравнения альтернативного Slave Boot режима; он не является предписанием менять boot strap CP100FX.
- [`Bit-reverse loader stream for ADSP-214xx SPI slave boot (ADI EngineerZone)`](https://ez.analog.com/dsp/software-and-development-tools/cces/a/documents/DO16077/bit-reverse-the-loader-file-in-the-adsp-214xx-spi-slave-boot-mode): относится к Slave Boot; не переносить его настройки на Master Boot без сверки с текущей версией CCES и HRM.

