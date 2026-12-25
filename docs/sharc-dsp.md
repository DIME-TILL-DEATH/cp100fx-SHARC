# Управление SHARC DSP

## DEV_BOARD и MONO

Ветки SHARC `feature/dsp-module-framework` и [STM32](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/tree/feature/dsp-spi-control) используют [SPI v1](spi-control-v1.md). Для холодного старта нужен бинарный LDR для **SPI Master Boot ADSP-21489**. Владелец кладёт образ в `src/application/` репозитория STM32 до сборки. Обычный Release DXE используется для отладки. Проверьте настройки генерации загрузчика в CCES отдельно от сборки DXE.

| STM32 | Образ | SHARC | CLKIN | BICK | READY / RESET / CS | PDN / CS кодека |
|---|---|---|---|---|---|---|
| DEV_BOARD | `Pangaea_CP100FX_NAM_DEV.ldr` | DEV_BOARD | 25 МГц | DAI_P06 | PC15 / PC0 / PB14 | PB8 / PB9 |
| MONO | `Pangaea_CP100FX_NAM_MONO.ldr` | MONO_MODEL | 24,576 МГц | DAI_P05 | PB9 / PA0 / PA1 | PA10 / PC7 |

Образы хранятся под разными именами. Выбор зависит от MODIFICATION. При смене платы выполнить чистую сборку STM32. Для DEV_BOARD установить [перемычку XP2-43 ↔ XP2-30](board-pinout.md) для MCLK. STEREO остаётся на прежнем образе.

### Холодный старт

1. STM32 удерживает RESET_DSP и PDN низкими. По обеим схемам BOOT_CFG[2:0] = 001. Во время загрузки CS у STM32 вход с подтяжкой. SPI2 работает ведомым, 8 бит, mode 3, LSB first. Первый ноль подготовлен до снятия RESET. На время команды чтения и адреса идут всего четыре нулевых байта, далее байты LDR как есть. См. ADSP-214xx HRM, гл. 24. При остановке SCK ожидание ограничено. Конец передачи не доказывает запуск.
2. [SHARC](../sharc-cces/source/cp100fx_app.c) устанавливает MASTER/EXPRESSION 127/127, поднимает DAI_P07, запускает PCG, память, цепочку и SPORT/DMA. Через 64 завершённых блока при 32 кадрах (расчётно 41,94 мс DEV_BOARD или 42,67 мс MONO) готовит приём заголовка SPI и опускает READY. При ошибке DMA или в режиме профилирования без аудио READY остаётся высоким.
3. После устойчивого низкого READY STM32 читает INFO (`80 00`, ответ DSP1) и пишет MASTER.PARAMS (`01 7F 7F 7F` при холодном старте). Автоматического чтения MASTER нет. SPI теперь 8 бит MSB first, многобайтные поля LE.
4. После записи STM32 ждёт минимум 5 мс, поднимает PDN, спустя минимум 100 мс пишет A264 и A103 (A102 при mute), ещё через минимум 15 мс пишет A301. Это 16-битные слова AK4621 под отдельным CS. Далее опрашиваются LOAD, FAULTS и выбранный индикатор. Пресеты и длинные объекты при запуске не передаются.

### Перезапуск только DSP и приёмка

- На холодном старте проверить SCK, направление MISO, CS на DPI_P05, переход от загрузчика к приёмнику SPIA, первые два кадра, READY, PDN, оба канала и фактическую частоту LRCK. Полную последовательность с реальным LDR ещё предстоит проверить.
- Изменить MASTER. В CCES остановить ядро (Halt Processor), загрузить совместимый DXE для той же платы и запустить Run/Resume без сброса STM32. Само переключение Halt не загружает программу. Высокий READY вне кадра или ошибка обмена инициирует сброс кодека и повтор шагов 2–4 с последними уровнями и mute. LDR повторно не передаётся. Аппаратный RESET без DXE снова запускает ROM, которому нужен источник образа.
- При остановке с низким READY обнаружение возможно только при следующем обмене. Повторить остановку в покое, во время SPI и запуска кодека. Проверить рост `session.sessions в TSharcTask::Code`, `online`, LOAD и FAULTS. Отсутствие щелчков при потере тактов не гарантировано. При загрузке DXE без READY и INFO кодек останется в сбросе.

## Историческая схема MONO/STEREO

Ниже описан прежний режим STM32 с серийными LDR. Сейчас он сохранён только для STEREO.

## Кратко об устройстве

Основные части реализации:

| Файл | Назначение |
| --- | --- |
| [`src/application/periphery/sharc.h`](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/periphery/sharc.h) | Публичные низкоуровневые функции SPI, загрузки и передачи параметров/данных |
| [`src/application/periphery/sharc.cc`](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/periphery/sharc.cc) | Настройка SPI2, передача загрузчика, ожидание готовности DSP, отправка preset-данных и параметров |
| [`src/application/tasks/sharc_task.h`](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/tasks/sharc_task.h) и [`sharc_task.cc`](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/tasks/sharc_task.cc) | Очередь команд и единственная задача, последовательно выполняющая операции обмена |
| [`src/application/module_parameter.h`](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/module_parameter.h) | Адреса DSP-модулей и структура описания параметра |
| [`src/application/preset.h`](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/preset.h) | Формат preset в MCU, размеры и расположение данных кабинетов |
| [`src/application/periphery/gpio.cc`](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/periphery/gpio.cc) | Пины SPI, сброса DSP, выбора устройства и сигнала готовности |
| [`src/application/main.cc`](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/main.cc) | Порядок запуска DSP и задач |
| [`src/options.mk`](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/options.mk) | Выбор аппаратной конфигурации; для стенда использовать `DEV_BOARD` |

Пользовательские настройки проходят из обработчиков UI/аксессоров в `SharcTask` (например, `accessors/*_setters.cc`), затем из очереди — в функции `DSP_*` файла `periphery/sharc.cc`. Передача данных SPI выполняется синхронно в контексте `SharcTask`; обычные вызывающие задачи лишь ставят команду в очередь.

## Запуск и инициализация

В `main()` порядок такой:

1. `HW_GpioInit()` и `HW_ExtiInit()` подготавливают GPIO и линию готовности.
2. `SHARC_SpiInit(SPI_SLAVE)` настраивает SPI2 как ведомый для загрузки, затем `SHARC_StartupLoad()` отправляет загрузчик.
3. `SHARC_SpiInit(SPI_MASTER)` переключает SPI2 в режим ведущего для последующего обмена.
4. После запуска кодека вызывается `SHARC_LoadAllData()`.
5. Создаётся `SharcTask`; в начале `TSharcTask::Code()` создаётся очередь, затем вызывается `System::setStartupValues()`, после чего задача обслуживает очередь.

`SHARC_StartupLoad()` отправляет нулевое слово, поднимает линию сброса DSP (`PA0`), отправляет ещё три нулевых слова, затем побайтно передаёт встроенный `.ldr`. Для `__STEREO_MOD__` это `Pangaea_CP100FX_stereo.ldr`; для `__MONO_MOD__` выбирается `Pangaea_CP100FX_1.ldr` или `Pangaea_CP100FX_1_duble_fir.ldr` по `System::cab_type`. Внутренний формат загрузчика и подтверждения загрузки в доступном коде не описаны.

`SHARC_LoadAllData()` проходит номера preset от `0` до `98`. Для каждого успешно прочитанного `EEPROM_LoadPreset()` отправляются номер preset дважды, данные основного кабинета, вторичный поток кабинета/aux и 512 байт `modulesBuf`. Перед блоками и каждым sample-пакетом вызывается `SHARC_WaitForReady()`. По завершении отправляются два слова `100`, затем функция дожидается опустошения SPI и снимает выбор DSP. В Mono вторичный поток выбирается из `cab2Data` при стереоконфигурации кабинета и из `cabAuxData` иначе; в Stereo используется `cab2Data`.

## Аппаратный обмен

`SHARC_SpiInit()` использует SPI2, 2-линейный full-duplex, `CPOL=High`, `CPHA=2Edge`, prescaler `/2`, CRC polynomial `7`. В режиме загрузки задаются 8 бит, LSB first и slave; в рабочем режиме — 16 бит, MSB first и master. NSS программный. SPI-пины, назначенные в `HW_GpioInit()`: `PB13`, `PC2`, `PC3`; отдельная линия выбора DSP — `PA1`; сброс — `PA0`; вход обратной связи DSP — `PB9`.

`HW_ExtiInit()` связывает `PB9` с `EXTI_Line9` по спадающему фронту. При этом `SHARC_WaitForReady()` не ожидает обработчик IRQ: он опрашивает pending-флаг EXTI, очищает его и возвращается. Перед передачей данных SPI `SHARC_SendData()` ждёт `TXE`; в конце транзакций код ждёт `TXE` и сброса `BSY`, затем поднимает `PA1`.

### Обмен отдельным параметром

`DSP_SendParameter(module, parameter, value)` ждёт готовность DSP, опускает `PA1` и отправляет два 16-битных слова:

1. `parameter | (value << 8)` — адрес параметра в младшем байте, значение в следующем;
2. `module` — адрес DSP-модуля.

Затем функция ждёт завершения SPI и поднимает `PA1`. Адреса перечислены в `dsp_module_address_t` в `module_parameter.h`; при изменении протокола именно этот enum и отправители являются источником истины. Передавать значение `value=0` по умолчанию можно для вызовов, где вызывающий код использует только `parameter`.

### Передача данных кабинетов и preset

- Один impulse response передаётся как 4096 троек байтов (`CAB_DATA_SIZE = 4096 * 3`, то есть 12 288 байт). Каждый sample преобразуется в 32-битное слово и отправляется двумя 16-битными передачами: сначала `sendBuf >> 16`, затем `sendBuf`.
- `DSP_SendPrimaryData()` начинает пакет двумя словами: номер preset, затем `DSP_ADDRESS_CAB_DATA_PRIMARY`; после основного массива передаёт 512 байт данных модулей парами `0`, байт данных.
- В Mono, если конфигурация кабинета не стерео, за основным массивом отправляется и `cabAuxData`. В Stereo этот дополнительный массив этим вызовом не передаётся.
- `DSP_SendCab2Data()` начинает передачу номером preset и `DSP_ADDRESS_CAB_DATA_SECONDARY`, затем отправляет один массив из 4096 sample.
- При `nullptr` основного/aux/вторичного массива код отправляет заглушку: первый sample `0x7fffff00`, оставшиеся — нули. `DSP_SendCab2Data(nullptr, ...)` возвращается без отправки; операции `eraseCab2()` фактически попадают в `DSP_SendCab2Data(nullptr, ...)`, поэтому этот путь не передаёт нулевой массив.

Код MCU показывает порядок и размеры передаваемых слов, но не раскрывает, как DSP интерпретирует номер preset, командные адреса или значения sample.

## Использование из приложения

Для изменения параметра используйте очередь, а не вызывайте `DSP_SendParameter()` напрямую из UI/других задач:

```cpp
SharcTask->setParameter(DSP_ADDRESS_AMP, parameterAddress, value);
```

Для данных доступны `sendPrimaryData()`, `sendCab1Data()`, `sendCab2Data()`, `eraseCab1()` и `eraseCab2()` в `TSharcTask`. Типичные вызовы находятся в `preset.cc`, `accessors/ir_setters.cc` и меню выбора кабинета. `setParameter()` и методы передачи упаковывают структуру команды и добавляют её в очередь; фактический вызов низкоуровневой функции выполняет `TSharcTask::Code()`.

Учитывайте, что команда очереди копирует указатели на буферы, а не сами массивы. Буферы должны оставаться валидными и неизменными до фактической обработки команды. Методы `TSharcTask` не проверяют результат постановки в очередь; очередь имеет длину 32, создаётся при запуске задачи, а отправки из ISR используют отдельный API FreeRTOS.

## Отладка и ограничения

1. При отсутствии обмена сначала проверьте `HW_GpioInit()`: SPI2 (`PB13/PC2/PC3`), `PA1` (выбор DSP), `PA0` (сброс) и `PB9` (feedback). Проверьте конфигурацию фронта и линии `EXTI9` в `HW_ExtiInit()`.
2. Убедитесь, что вызовы выполняются после создания `SharcTask`, а отправляемые буферы живут достаточно долго. `sendPrimaryData()` с нулевым `modulesData` прекращает отправку без транзакции.
3. При анализе логического анализатора учитывайте переключение SPI slave 8-bit/LSB-first при старте и master 16-bit/MSB-first в рабочем режиме, а также импульсы `PA1` вокруг операций.
4. Ожидание готовности (`SHARC_WaitForReady()`), `TXE` и `BSY` реализовано busy-wait без таймаута и без сообщения об ошибке. Если DSP не выставит готовность или SPI не завершит передачу, соответствующая операция может зависнуть.
5. `TSharcTask::Command()` возвращает статус очереди, но публичные методы его игнорируют; при заполненной очереди вызывающий код не получает уведомления о потерянной команде.

Репозиторий не содержит исходников DSP, спецификации внешнего электрического интерфейса или тестов, которые проверяли бы совместимость пакетов с конкретной версией DSP. Для изменения формата обмена необходимо дополнительно сверить его с прошивкой SHARC/аппаратной спецификацией.

## NAM model transfer (integration pending)

A2-Full N2P1 folded is validated in standalone baked real audio on ADSP-21489. Existing STM32↔SHARC protocol has not been extended for NAM. Coordinate new framing/word order and activation/reset with both repositories; existing IR/preset handling is not implemented N2P1 transport. See [N2P1](nam/a2-full-n2p1-format.md) and [audio integration and telemetry](nam/audio-isr.md).
