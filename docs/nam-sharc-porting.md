# NAM → SHARC: план переноса и реализации

## Цель и границы

Получить максимально быструю real-time реализацию NAM на ADSP-21489. Главный технический приоритет — вычислительные ядра, SHARC SIMD, размещение/упаковка данных и планирование памяти. Переносимая host-реализация нужна как эталон корректности, а не как конечная архитектура DSP.

Плата и базовый аудиотракт считаются проверенными владельцем. Работа ведётся над NAM kernels и измерением cycles/sample на целевом SHARC; повторный hardware bring-up не является текущим этапом.

## Зафиксированные решения

1. Все исходники NAM для SHARC находятся в **`sharc-cces/source/nam/`**. Host/reference код, конвертер и SHARC kernels группируются внутри; тесты — в `sharc-cces/tests/nam/`, постоянная документация — в `docs/nam/`.
2. SHARC получает компактный бинарный профиль. JSON разбирается только на ПК; SHARC не зависит от JSON, файловой системы или heap-heavy object graph.
3. Для первого этапа одна активная модель загружается непосредственно во внутреннюю память ADSP-21489. SDRAM, библиотека профилей, hot-swapping и универсальный менеджер моделей сейчас вне scope.
4. Цель формата — не универсальная сериализация тензоров, а **готовый к исполнению layout**: веса заранее упакованы конвертером в порядок чтения конкретным kernel. В runtime нет транспонирования, переупаковки или декодирования весов.
5. Приоритет реализации: **A2-Full → A2-Lite → A1 → остальные**. A2-Full выбран первым целевым SHARC kernel, поскольку восемь каналов удобно группируются в четыре SIMD-пары.
6. A2-Lite C reference реализуется независимо: математическая структура сверяется с NeuralAmpModelerCore и `nam_a2.c` hx-stomp-nam, но исходный C/assembler автора не копируется.
7. Для A2-Lite отдельно исследовать scalar и SIMD варианты; для трёх каналов проверить схему «одна SIMD-пара + одиночный хвост» и альтернативное размещение, измерив реальный выигрыш.
8. Для A2-Full изучить two-PE scheduling, парное размещение весов и memory scheduling из опубликованного проекта, реализовав собственные kernels.
9. Аудиоинтеграция выполняется внутри существующего block callback и не меняет SPORT/DMA/SRU архитектуру.
10. Основные references: [NeuralAmpModelerCore](https://github.com/sdatkinson/NeuralAmpModelerCore) — математическая спецификация/reference outputs; [nocaseguy/hx-stomp-nam](https://github.com/nocaseguy/hx-stomp-nam) — SHARC optimization/performance reference.

## Аппаратная платформа и память

### ADSP-21489 против ADSP-21469

| Свойство | ADSP-21489 | ADSP-21469 |
|---|---:|---:|
| Максимальная частота | 450 MHz | 450 MHz |
| Пиковая производительность | 2.7 GFLOPS | 2.7 GFLOPS |
| Внутренняя RAM | 5 Mbit (~640 KiB) | 5 Mbit (~640 KiB) |
| Вычислительная архитектура | SHARC SIMD, 2 PE | SHARC SIMD, 2 PE |
| Внешняя память | 16-bit SDR SDRAM interface | DDR2-capable external interface (not used by hx-stomp-nam NAM kernels) |
| Link Ports | — | 2 |
| Корпус | LQFP/LFCSP варианты | 324-ball BGA |

По вычислительной мощности эти DSP сопоставимы: одинаковая максимальная частота, SIMD-ядро и заявленный пик. Поэтому циклы/сэмпл и оптимизации hx-stomp-nam полезны как начальная оценка для ADSP-21489. Однако пропускная способность, latency и настройки внешней памяти различаются. Важно: 32 MB SDRAM в HX Stomp подключена к LPC4350, а не к ADSP-21469; NAM weights и hot state в hx-stomp-nam размещены во внутренней памяти SHARC. Не использовать hx-stomp-nam как доказательство работы NAM из внешней памяти.

У ADSP-21489 внешний порт с SDRAM доступен не во всех корпусах; схема нашей платы показывает 176-lead вариант. Перед включением SDRAM сверить точный установленный корпус и разводку по BOM/PCB.

### SDRAM — отложено

SDRAM MT48LC16M16 физически присутствует на плате, но **не входит в текущую реализацию NAM**. Не тратить время на CCES init, LDF regions, memory tests или benchmark внешней памяти до отдельного решения. На первом этапе одна активная модель и весь её runtime working set должны помещаться во внутренней памяти SHARC. Это ограничение нужно учитывать при выборе профиля и kernel layout; приоритет — минимальные cycles/sample и максимальный запас audio deadline.

## Архитектура загрузки модели

Поток данных:

```text
NAM JSON / WAV (ПК)
       |
       v
PC converter (первый этап)
  - parse JSON / metadata
  - validate architecture + tensor shapes
  - convert float / layout / alignment
  - emit compact binary + checksum
       |
       v
STM32F405
  - receive/store model blob
  - existing SPI bulk-transfer mechanism (IR-like)
       |
       v
ADSP-21489
  - receive blob into internal SHARC memory
  - validate header, version, lengths, checksum
  - bind prepacked weights and static runtime state
  - start selected kernel without runtime tensor repacking
       |
       v
NAM DSP Process() in audio callback
```

SHARC не должен иметь зависимости от JSON, filesystem, heap-heavy object graph или динамической регистрации типов на runtime. Загрузка/валидация модели выполняется вне audio callback. Во время обработки запрещены malloc/new, блокирующие SPI операции и непредсказуемые аллокации.

### Рекомендуемая форма бинарного профиля NAM

Выбираем **flat, 32-bit-word based, kernel-ready container**. Он оптимален для нашего ограничения: одна модель, загрузка до старта аудио, отсутствие runtime распаковки, прямое чтение весов ядром.

- Fixed header из 32-bit words: magic, format version, architecture/kernel-layout ID, header words, total words, sample-rate tag, model flags, layer count, payload offset/length, CRC32 и reserved words. Никаких 8/16-bit полей в wire layout.
- Layer directory: фиксированная запись на слой с 32-bit offsets/lengths и размерами/параметрами, нужными для валидации и инициализации. Offsets абсолютные от начала blob либо явно от payload — выбрать один вариант в спецификации; рекомендуем абсолютные word offsets.
- Payload: IEEE-754 float32 weights/biases и при необходимости scalar coefficients. Все offsets и размеры в 32-bit words, alignment минимум 2 words для парного SIMD layout; дополнительные требования выравнивания определяются конкретным kernel и linker memory-bank placement, а не жёстко зашиваются в общий формат.
- Weights stored in **execution order**, не в исходном Eigen row-major/column-major порядке. Конвертер создаёт A2-Lite layout и A2-Full layout отдельно, если их kernel потребует разной упаковки.
- Для 3-channel A2-Lite формат должен позволять сравнить два представления: packed pair (channels 0/1) + scalar tail (channel 2), и alternative grouping. Не вводить лишнюю дублирующую копию весов до измерений.
- Не использовать указатели, native struct dumps, heap allocation или runtime transpose. Все проверки границ выполняются в load/init path, не в Process().
- Внутренний runtime descriptor — обычные указатели/поля, создаваемые после проверки blob; формат на диске/проводе остаётся endian-explicit.

Перед фиксацией ABI проверить реальные ограничения CCES/SHARC по addressability и linker sections. На текущей платформе C transport использует 32-bit words; не полагаться на дешёвую адресацию 8/16-bit C типов.

Передача по SPI остаётся отдельной интеграционной задачей: текущий этап не меняет общий STM32↔SHARC протокол, пока не готовы размер/формат blob и измеренная модель.

Передача по SPI: повторно использовать существующую bulk/IR семантику, но модель должна иметь собственный тип объекта/команду и длину. Не предполагать, что модель помещается в текущий IR buffer или что текущий лимит пакета подходит; проверить протокол STM32 и SHARC совместно.

## Структура портируемого ядра

Граница NAM-кода — `sharc-cces/source/nam/`; тесты находятся в `sharc-cces/tests/nam/`, документация — в `docs/nam/`.

- `nam_types.h`: фиксированные типы, конфигурации и error codes.
- `nam_model.h/.c`: parsed compact model descriptor, offsets и validation.
- `nam_math.h/.c`: собственный интерфейс вместо Eigen.
- `nam_runtime.h/.c`: Init / Reset / Process API, без аллокаций в Process.
- `nam_a2_lite.*`, `nam_a2_full.*`, `nam_a1.*`: архитектурные ядра.
- host tests: tensor layout, reference vectors, determinism, boundary conditions.

API эскиз:
- `NAM_Init(model_blob, workspace, config)`
- `NAM_Reset(state)`
- `NAM_Process(state, input, output, frames)`

Точные типы/ABI и обработка ошибок будут определены после изучения исходников Core и hx-stomp-nam.

## Eigen replacement: этап 1

Цель — не реализовать Eigen на SHARC, а заменить используемый Core subset собственными функциями и типами. Сначала составить инвентаризацию фактически используемых Eigen API по каждому исходнику Core.

Предлагаемые primitive operations:
- vector/matrix views с явными pointer, rows, cols, stride;
- dot product / MAC;
- matrix-vector multiply;
- matrix-matrix multiply только если реально требуется;
- elementwise add/multiply;
- bias add;
- activation functions (tanh, sigmoid, ReLU/варианты);
- copy/zero/transpose или weight-layout conversion при загрузке.

Требования:
- no heap allocation в realtime;
- размеры известны из validated model config;
- preallocated workspace/state;
- явные strides и memory placement;
- сначала scalar C/C++ implementation для точности и тестов;
- затем SHARC SIMD intrinsics/assembly и memory scheduling;
- избегать общего Eigen expression-template слоя: он не нужен и может мешать оптимизации.

Сверять каждую операцию с Core и hx-stomp-nam: порядок MAC, layout весов, padding, dilation, residual/skip, activation, state update, precision. Сначала добиваться совпадения output с Core, затем оптимизировать. Любое изменение порядка суммирования может менять floating-point результат.

## Очерёдность реализации

### 0. Общий A2 reference и измерительная база
- Зафиксировать upstream NeuralAmpModelerCore revision и подготовить golden vectors.
- Сопоставить A2 computation graph в Core и опубликованном описании `nam_a2.c`.
- Создать независимый portable C reference для 3- и 8-канального A2 с собственными math primitives.
- Подготовить host harness, baseline accuracy и kernel-ready binary converter.

### 1. A2-Full SHARC (первый оптимизированный kernel)
- Реализовать scalar baseline и независимый 8-channel SIMD/two-PE kernel.
- Сравнить pairwise weight layout, PE scheduling, memory-bank placement и ring-buffer стратегии.
- Измерить cycles/sample, cycles/block, worst-case и memory footprint на ADSP-21489.
- Профилировать convolution/MAC, activation, state update и memory stalls; оптимизировать наиболее дорогие участки.
- Не считать симуляторные instruction counts эквивалентом hardware cycles.

### 2. A2-Lite SHARC
- После A2-Full реализовать 3-channel вариант и сравнить scalar/SIMD pair-plus-tail, альтернативные PE schedules и векторизацию по frames.

### 3. A1
- Реализовать необходимые A1 варианты, начиная с реально используемой модели/конфигурации.
- Не предполагать, что A1 Standard/Lite/Feather/Nano — отдельные архитектуры: определить их mapping по upstream config.
- Сравнить стоимость разных размеров/числа channels.

### 4. Остальные архитектуры
После A2/A1 выбрать приоритет по потребности и доступному CPU/RAM:
- LSTM;
- ConvNet;
- Sequential/container architectures и прочие варианты Core — только после анализа полезности и бюджета.

## Производительность и критерии приёмки

При 450 MHz и DEV_BOARD sample rate 48,828.125 Hz бюджет равен 9,216 core cycles/sample, 294,912 cycles на 32 frames и 589,824 cycles на 64 frames (до учёта ISR/DMA и прочей DSP нагрузки).

Для каждой модели фиксировать:
- cycles/sample и cycles/block;
- worst-case, а не только среднее время;
- процент audio deadline и остаточный headroom;
- internal SRAM footprint;
- качество совпадения с Core (max abs error, RMS error, ESR);
- поведение при смене пресета и загрузке профиля.

Критерий — стабильная обработка без underrun/overrun и с достаточным запасом под остальной DSP pipeline, а не достижение теоретического GFLOPS.

## SHARC-specific reference: hx-stomp-nam

[https://github.com/nocaseguy/hx-stomp-nam](https://github.com/nocaseguy/hx-stomp-nam)

Реализация для ADSP-21469 — близкого четвёртого поколения SHARC. Автор публикует измерения и сравнение результата с NeuralAmpModelerCore. Использовать для изучения:
- A2-Full graph и порядок вычислений;
- layout/packing весов и временных буферов;
- convolution implementation;
- SIMD/assembly оптимизации;
- internal/external memory placement;
- cycle counting и headroom в реальном audio pipeline.

21469 и 21489 имеют одинаковые заявленные 450 MHz / 2.7 GFLOPS и 5 Mbit SRAM. Возможности их внешних memory interfaces различаются, но это не влияет на главный reference: HX Stomp SDRAM подключена к LPC4350, а NAM kernels используют внутреннюю память ADSP-21469. Вычислительные идеи и cycle measurements полезны как ориентир; итоговую производительность подтверждать на ADSP-21489.

## Ограничения и правила использования reference

- Текущий CCES project и audio path уже существуют; NAM подключается в block callback, SPORT/DMA/SRU не переписываются.
- SDRAM отложена; модель и рабочее состояние должны помещаться во внутреннюю SHARC memory.
- JSON parsing только на host; никаких malloc/new и блокирующих операций в audio Process().
- Из `hx-stomp-nam` используем алгоритмические идеи и опубликованные измерения. Не копируем C/assembler исходники.
- Сохраняем авторство и ссылку на проект: [nocaseguy/hx-stomp-nam](https://github.com/nocaseguy/hx-stomp-nam). Перед использованием любых фрагментов чужого кода отдельно проверять лицензию; текущий план не предполагает переноса кода.
- Не заявлять о real-time, пока worst-case измерение на ADSP-21489 не подтвердит deadline margin.
