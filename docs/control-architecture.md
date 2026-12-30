# Управление SHARC и загрузка A2-Full

## Исторический аудит (до внедрения DSP3)

До изменения автомат SPI уже отдельно обрабатывал CS, DMA, тайм-ауты и выдачу READY. Слабое место находилось за ним. В registers.c один диспетчер разбирал SYS, точки измерения и MASTER, а put32 использовал METER_EPOCH_OFFSET для старшей половины произвольного числа. Добавление длительной загрузки в тот же обработчик привязало бы время READY к проверке всей модели. Вторая проблема — прежний загрузчик сразу после проверки записывал рабочие банки. Во время воспроизведения это привело бы к гонке с аудиообработчиком.

## Границы ответственности

| Слой в sharc-cces/source | Владелец и контракт |
|---|---|
| [board/spi_port.c](../sharc-cces/source/board/spi_port.c) | Регистры SPIA, DMA и физические сигналы |
| [control/transport.c](../sharc-cces/source/control/transport.c) | Один кадр. Подготовить чтение до разрешения. Запись передавать только после полного DMA и CS↑. Между кадрами при свободной шине дать один шаг фоновым обработчикам |
| [control/wire.h](../sharc-cces/source/control/wire.h) | Единый для двух процессоров контракт направлений, размеров в октетах, адресов и смещений. В [octets.h](../sharc-cces/source/control/octets.h) преобразование LE для адресуемых слов SHARC |
| [control/registers.c](../sharc-cces/source/control/registers.c) | Диспетчер SYSTEM/MASTER и слотов текущего профиля, проверка кадра, SLOT_STATUS, разрешённые типы, вызовы read/write/service |
| [system_registers.c](../sharc-cces/source/control/system_registers.c) | Согласованные снимки производительности и индикаторов, доступ только на чтение |
| [master_registers.c](../sharc-cces/source/control/master_registers.c) | Диапазон 0…127. Один и тот же вызов публикации для скаляра и пары |
| [nam_registers.c](../sharc-cces/source/control/nam_registers.c) | Сессия, CRC кадра, индекс, статус, переходы между операциями. Сюда не попадают пути файлов и адреса рабочих банков |
| [modules/nam/nam_update.c](../sharc-cces/source/modules/nam/nam_update.c) | Согласование с DSP-модулем, ожидание OFF, установка и ожидание ACTIVE |
| [nam_pipeline_loader.c](../sharc-cces/source/modules/nam/pipeline/nam_pipeline_loader.c) | Память, проверка N2P1, восстановление таблицы, очистка колец и однократное преобразование folded |
| [modules/nam/nam.c](../sharc-cces/source/modules/nam/nam.c) | Владение вычислительным ядром, плавное выключение, прогрев, переход к обработанному сигналу и диагностика |

IR: control/ir_registers.c owns the SPI session, packet CRC and PCM24 decoding; modules/ir/ir.c owns the source-independent ticketed inactive-bank writer, energy accumulation, normalization and activation. Future RAM sources use the same writer (see [IR](ir-fira.md)); no producer writes coefficients directly or normalizes them in the Audio ISR. The completed FIRA job determines the bank-specific normalization. A local activation supersedes the wire image identity, preventing reuse of a stale SPI CRC.

## Добавление параметра

1. Определить единицы, диапазон, доступ, тип и номер в wire.h двух проектов. Для локального скаляра использовать общий U16 диапазон wire_length; проверять допустимость параметра по типу и слоту в диспетчере/модуле. Для нового формата кадра согласовать размер на обоих процессорах. Не полагаться на sizeof структур.
2. Для существующего модуля изменить только его обработчик и модель. Новый тип подключить через resolver ops и правила допустимости слота; отдельные обработчики требуются только для специальных фиксированных операций, например контейнеров. Порт, DMA и автомат CS остаются общими.
3. Проверить всё тело до публикации. Для скаляра применять явное сопоставление с внутренним параметром цепочки и cp100fx_dsp_set_parameter. Для связанных полей публиковать один согласованный снимок на границе блока. Для длительных операций отделять приём от выполнения, предоставлять статус и ограничивать работу за один шаг.
4. На STM32 привязать параметр к общему setter и типизированной команде. Проверить отказ при другой ширине, неверном направлении, выходе за диапазон и обрыве CS. Запустить sharc-cces/tests/run_control.sh и парные tests/dsp/run.sh в STM32.

## Владение моделью

Последовательность и размеры команд приведены в [SPI DSP3](spi-control.md). До ACTIVATE текущие рабочие банки принадлежат аудиообработчику. Вторая копия работающей сети не нужна. Файл передаётся только в отдельное хранилище nam_pipeline_staging. При COMMIT процессор перечитывает его по 16 слов, сверяет CRC32 всего файла и CRC32 полезных данных, затем проверяет заголовок, адреса, размеры, непересечение, таблицу и разнос банков. Ошибка до ACTIVATE оставляет старую модель в работе.

При ACTIVATE модуль получает ENABLE=0. Текущий звук переходит за четыре блока к сухому сигналу. Фоновая задача ждёт OFF или остановленного состояния FAULT. Статус loading исключает повторный вход в вычислительное ядро. За один шаг копируется либо очищается до 128 слов одного диапазона. Исходная таблица уже содержит проверенные начальные указатели записи. Их копирование и обнуление 25 колец повторяют результат _nam_reset без вызова ASM с длительной маскировкой IRQ. После folded-подготовки модуль публикует готовность последней записью. Прогрев проходит на 224 обычных входных блоках, затем за четыре блока возвращается обработанный звук. MASTER и EXPRESSION действуют на конечный выход, в том числе на сухой сигнал.

После начала перезаписи банков отмена запрещена. При отказе установки или исполнения защищённый путь остаётся сухим, автоматического отката к прежним весам нет. При потере связи после ACTIVATE состояние на STM32 может быть неизвестно. Для повторной загрузки выбрать файл снова. Сброс SHARC очищает модель и IR; STM32 восстанавливает MASTER и известные скалярные настройки через Session, содержимое контейнеров требуется загрузить повторно. Не управлять отладочными переменными NAM во время загрузки.

## Проверка на плате

Сделать Refresh, Clean и сборку Release с выбранной платой, CP100FX_NAM_AUDIO_TEST=0 и CP100FX_NAM_PROFILE=0. Проверить в MAP все новые исходники и cp_dma_limit ≤ 0xC0600. DSP3 оставляет 2 слова заголовка SPI в cp_dma (расчёт 402 из 512 до выравнивания), тело 1542 слова вынесено в cp_spi, проверить cp_spi_start/limit в Block 2 rest. Использовать текущую MAP для подтверждения. Проверить также запас обычного кода, стека и памяти данных. Новая сеть не требует внешней SDRAM.

Снять READY, CS и SCK при повторной загрузке с активным Full, определить максимальную задержку grant и rearm, особенно при финальной проверке таблицы. Сверить nam_ctx.crc с полем 6 N2P1, состояние ACTIVE, счётчики ошибок DMA, MODE1, превышения бюджета и пиковое время Audio ISR. Проверить переход на сухой сигнал и обратно на слух. Прежние измерения запечённой модели не подтверждают эти режимы.

## IR

`control/ir_registers.c` validates the staged PCM24 image; `modules/ir/ir.c` alone switches coefficient banks and controls audio lifecycle. The foreground writes only the inactive bank. See [IR/FIRA](ir-fira.md). NAM and IR maintain independent transaction and audio states.

NAM_ENABLE (12:01, U16) forwards to the existing NAM descriptor. Model replacement remains owned by nam_update; scalar enable is rejected during installation. No new audio ISR entry point.

Gate is a fixed module (slot 3, wire 0x13) with an optional input sidechain and normal serial process stage after NAM, before IR. The register adapter publishes only scalar enable or calculated single-word coefficients; all detector, gain and bypass state remains inside modules/gate. The effect-library oracle remains independent. See [gate](gate.md).

A2-Full runtime uses a single context-aware ops interface for fixed and FX modules. NAM and IR upload handlers obtain the actual context from the chain; DSP3 slot addresses and the existing bulk status body layout are defined in wire.h. Gate detects raw ADC L, EQ1/FX1/NAM consume L, and mono bypass is L duplicated. Scalar TYPE/ENABLE/local U16 and SLOT_STATUS are part of DSP3.
