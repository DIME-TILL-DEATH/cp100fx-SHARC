# Управление SHARC DSP

Актуальный режим управления DEV_BOARD с DSP_SPI_CONTROL=1 описан в [SPI v1](spi-control-v1.md). Далее приведён независимый режим без обмена и историческая справка об оригинальном серийном протоколе.

## Запуск DEV_BOARD через READY

Для Debug, Release и SDRAM использовать `DEV_BOARD`, `CP100FX_STANDALONE_BRINGUP=1` и [согласованную STM32 dev](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/tree/dev) с `MODIFICATION=DEV_BOARD`. Старый standalone SHARC оставляет линию высокой, поэтому с новым STM32 кодек останется в сбросе. Нужна перемычка XP2-43 ↔ XP2-30.

1. DAI_P07 → RN10 → PC15. STM32 включает подтяжку вверх и удерживает AK4621 в сбросе (PB8 = 0). UI работает независимо от наличия DSP.
2. SHARC выставляет высокий уровень до PCG, проверки памяти и старта SPORT. Через 64 завершённых блока DMA (~42 мс для 32 кадров) он удерживает DAI_P07 на нуле. Сигнал означает готовность аудиотактов и DMA. Статус SDRAM проверяется отдельно.
3. [TSharcTask](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/tasks/sharc_task.cc) опрашивает уровень. После устойчивого нуля [драйвер AK4621](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/periphery/codec.cc) снимает PDN и настраивает кодек. При обнаружении высокого уровня он возвращает PDN в ноль и ждёт повторного старта. Простая пауза ядра в отладчике может оставить READY низким.
4. На стенде проверить оба порядка запуска, отдельный сброс STM32 и повторную загрузку DXE. В каждом случае проверить PC15, PB8, активность SDTO/SDTI с входным сигналом и звук обоих каналов. При отсутствии SHARC PB8 должен оставаться низким.

### Холодный старт без прошивки SHARC — проверка отложена

Ожидаемые уровни после инициализации GPIO и CODEC_Init на [STM32 DEV_BOARD 1046479](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/commit/1046479), до загрузки DXE. Это расчёт по коду, измерений пока нет.

- [ ] PC15 (READY) высокий, около 3,3 В. PB8 (PDN) низкий, около 0 В. Одновременный высокий уровень на обоих после инициализации требует проверки.
- [ ] PB9 (CS кодека) и PB14 (CS DSP) высокие. Нет активных MCLK, BICK, LRCK от PCG.
- [ ] Запустить SHARC без сброса STM32. После 64 блоков PC15 должен перейти в ноль. После минимум 5 мс устойчивого нуля PB8 должен подняться. Проверить настройку SPI2 и звук без ручного сброса.
- [ ] Проверить обратный порядок запуска и повторную загрузку DXE.

## SPI в режиме загрузки от STM32

Далее описан протокол MONO/STEREO. В standalone нет приёма пресетов и runtime SPI. Импульсы READY для передачи пар слов применяются только при включённом SPI-протоколе.

Документ описывает управляющий тракт SHARC в прошивке CP100FX. Описания внутренней прошивки DSP и спецификации протокола DSP в репозитории нет; ниже приведено только то, что подтверждается кодом MCU.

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
