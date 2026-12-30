# A2-Full: память, linker и квалификация SDRAM

Активный [memory.ldf](../../sharc-cces/memory.ldf) вне генератора CCES. system.svc генерирует startup и запасной app.ldf. Сохранять фиксированные диапазоны, IVT, stack/heap и KEEP. На DEV_BOARD Debug/Release штатно используют внешний staging и полный тест MS0 до DMA; SDRAM — отдельная диагностическая конфигурация с CP100FX_SDRAM_TEST=1. MONO/STEREO сохраняют внутренний staging; флаг CP100FX_USE_EXTERNAL_SDRAM=0 возвращает внутренний staging для Debug/Release DEV_BOARD. Все сборки включают folded ASM/ABI и N2P1 loader. Без опционального CP100FX_NAM_AUDIO_TEST штатное аудио gain-only; тестовый профиль включается отдельно.

## Проверенная MAP: Release baked NAM

Владелец предоставил cp100fx_sharc.map.xml для ADSP-21489/CCES 2.12.1, после успешного аппаратного запуска на ac38b38 (последующие коммиты до аудита — только документы). SHA256 XML: a5ce94ad85d39e4572364d81105821d2306a54ca000fd95b13c71fd83e050044. Проверены адреса, размеры, границы входных секций и отсутствие их пересечений в соответствующих областях, резерв MODEL/пулов, код и стек/куча. Отсутствуют g_nam_profile, nam_profile_variant_v2 и fast_push/fast_scalar/fast_ready: подтверждён folded-only layout. DXE/elfsyms отдельно не проверялся; MAP не измеряет runtime stack high-water. Неиспользуемые функции snapshot/reset не присутствуют в этой MAP (dead stripping); API остаётся в исходниках и включится при вызове из foreground.

| Область | Диапазон (включительно) | Бит | Занято/зарезервировано | Свободно |
|---|---|---:|---:|---:|
| IVT | 0x8C000–0x8C0A7 | 48 | 168 | 0 |
| Init NW | 0x8C0A8–0x8C0FF | 48 | 1 | 87 |
| NAM code/ABI | 0x8C200–0x8C7FF | 48 | 538 | 998 |
| Application SW | 0x125800–0x13BFFF | 16 | 7947 | 84213 |
| Pool 1 | 0xB2000–0xB9FFF | 32 | 32768 | 0 |
| Data/stack | 0xBA000–0xBBFFF | 32 | 8191 | 1 |
| Heap | 0xBC000–0xBDFFF | 32 | 8192 | 0 |
| Scratch | 0xC0000–0xC00FF | 32 | 198 | 58 |
| MODEL/head | 0xC0100–0xC03B7 | 32 | 696 | 0 |
| ABI save | 0xC03B8–0xC03F7 | 32 | 51 | 13 |
| DMA | 0xC0400–0xC05FF | 32 | 400 | 112 |
| Block 2 rest | 0xC0600–0xC7FFF | 32 | 25428 | 5804 |
| Pool 3 | 0xE0000–0xE7FFF | 32 | 32768 | 0 |
| SDRAM window | 0x200000–0x2031FF | 32 | 0 | 12800 |

NAM raw kernel/reset 176 NW words + ABI 362 NW words. _nam_process=0x8C200, _nam_reset=0x8C296, _nam_process_c=0x8C2B0, _nam_reset_c=0x8C365. NAM_IN/OUT/N=0xC0000/1/2, X=0xC0004, AL=0xC000C. RX/TX=0xC0400/0xC0480, TCB=0xC0500/0xC0508; DMA uses 400 words. Audio float arrays=0xBA002/0xBA022 (32 words each); perf report=0xBA071 (25 words). Stack 0xBA152–0xBBFFE, length 7852; heap 0xBC000–0xBDFFE, length 8190 (LDF end minus start; not occupancy). Alignment explains gaps in Block 1 input sections.

Baked image 0xC0600–0xC375E (12639 words, SHT_PROGBITS); workspace 0xC375F–0xC6953 (12789 words, SHT_NOBITS); no external allocation. Free 5804 words = 22.67 KiB. Without fixture, calculated Block 2 rest free 18443 words = 72.04 KiB if other placements unchanged; SDRAM staging releases another 12789 words to give 31232 words = 122 KiB. These are configuration-specific, not runtime free heap; recheck after changes. Hot pools actual packer occupancy 30218/32586 words; do not allocate unused fragments without changing the fixed layout. Do not sum unlike alias widths.

## Правила размещения

nam_workspace — один объект 12639 слов образа N2P1 + 50 записей по 3 слова = 12789 слов (51156 байт). nam_int -> nam_internal NO_INIT -> mem_block2_pm32_rest, nam_ext -> nam_external NO_INIT -> mem_sdram_cold. Окно NAM 0x200000–0x2031FF; workspace занимает 0x200000–0x2031F4, остаток 11 слов. Веса, история, код, DMA и scratch всегда в SRAM. Не добавлять произвольные объекты в nam_ext: загрузчик проверяет точный адрес. Отдельный диапазон mem_sdram_free 0x203200–0x9FFFFF принадлежит runtime-пулу; не размещать в нём статические input sections и не инициализировать внешние данные CRT. Для динамической активации использовать nam_pipeline_staging(), проверку полного N2P1 и nam_pipeline_load(), затем nam_reset_c(); исключительно вне активной inference. Подготовка folded выполняется автоматически в обычной сборке.

## SDRAM и ограничения платы

[Сверка схем DEV_BOARD и STEREO, маркировка и ограничения питания](../board-pinout.md#sdram-на-dev_board-и-stereo). Обе схемы подтверждают MT48LC16M16 на MS0. До испытаний сверить полный код D2 и D4 на DEV_BOARD, допустимые частоты, температурный диапазон и тайминги установленных деталей.

Ёмкость кристалла 16M × 16 = 32 МиБ. Контроллер упаковывает две передачи x16 в одно 32-битное слово. В LDF выделены диапазон NAM 0x00200000–0x002031FF (12800 логических слов) и отдельный runtime-пул 0x00203200–0x009FFFFF. Назначение `nam_ext` строго через `NO_INIT`. Загрузчик и CRT не должны записывать туда даже нули до инициализации. Общего размещения кода и данных во внешней области нет. Оба варианта буфера используют один объект `nam_workspace`.

[Код настройки](../../sharc-cces/source/memory/sdram.c) следует [HRM Rev. 1.1](https://www.analog.com/media/en/dsp-documentation/processor-manuals/adsp-214xx_hwr_rev1.1.pdf?isDownload=true), разделы 4-36…43, 4-156…159 и таблицы A-3, A-4, A-9, A-13…15, и [ADSP-21489 Rev. I](https://www.analog.com/media/en/technical-documentation/data-sheets/ADSP-21483_21486_21487_21488_21489.pdf), таблицы 20 и параметров SDRAM.

- Частота рассчитывается из CLKIN и текущих PLLM, INDIV, PLLD. Меняется только делитель внешнего порта, SDCLK = CCLK / 4. Прошивка не устанавливает 450 МГц. Например, при 400 МГц ожидаются 100 МГц, при 450 МГц ожидаются 112,5 МГц.
- Профиль 13 строковых и 9 столбцовых разрядов, четыре банка, CL3, tRAS 8, tRP 4, tRCD 4, tWR 3, tRFC = tRC = 12 тактов. При 112,5 МГц это соответственно 71,1 / 35,6 / 35,6 / 26,7 / 106,7 нс. SDCTL до SDPSS равен 0x2C071483 без учёта резервного бита 3. Проверить минимумы и допустимость CL3 по паспорту установленной детали.
- RDIV = floor(SDCLK в Гц / 256000) − 12 для 8192 обновлений за 32 мс. Примеры для 100 и 112,5 МГц дают 378 и 427. Контроллер запускается после стабилизации тактов, установки EPCTL.B0SD и SDRRC, задержки минимум 200 мкс, установки SDPSS и первого чтения. Раздел 4-157 и таблица A-15 описывают SDRS по-разному. Код проверяет занятость, SDPUA и фактическую запись/чтение.
- Тест проверяет бегущий бит и его инверсию, два взаимно обратных адресных шаблона, затем очищает рабочую область. В штатном полном тесте DEV_BOARD и диагностической SDRAM между первой записью шаблона и чтением есть выдержка минимум 64 мс. Проверяется весь объём; только явно выбранный частичный тест ограничен workspace. Доступ DMA к SDRAM не используется и не проверен.

В [sdram_hw.h](../../sharc-cces/source/memory/sdram_hw.h) макрос `CP100FX_SDSTAT0` читает регистр состояния IOP по адресу 0x1803 (HRM B-4, таблица A-15). Это адрес регистра контроллера. Данные в SDRAM начинаются с 0x00200000. В [main](../../sharc-cces/source/cp100fx_app.c) вызов `nam_pipeline_memory_init()` выполняется до старта аудио DMA.

## Подтверждённое состояние SDRAM и диагностика

D2 DEV_BOARD -4B (400 MHz), проверка D4 speed grade остаётся обязательной перед production. Владелец подтвердил READY status=2 на 29ea80e: PMCTL=0x00C20010 до настройки, EPCTL=0xF1, SDSTAT0=8, SDCTL=0x2B051373, SDRRC=0x304D8; расчётные SDCLK 100 MHz, refresh=378, control=0x2C071483 до SDPSS, sdstat=0. 12789 слов прошли destructive test, SDCLK 100 MHz измерено на R5. Тестируется только workspace, не вся SDRAM и не DMA. Звук восстановился после сброса STM32; согласованный READY описан в [protocol](../sharc-dsp.md).

Для standalone destructive qualification разрешены два точных предварительных PMCTL 0x00C20010 и 0x00D20010 при совпадении остальных регистров указанного пресета и цели 100 MHz. Источник предварительной настройки до CRT не установлен. Второй пресет наблюдался при trained status=-1/BUSY; после расширения guard [trained v3](trained-abi.md) прошёл, точный исходный PMCTL успешного запуска неизвестен. Не считать это проверкой горячего перезапуска SDRAM. В штатных DEV_BOARD Debug/Release разрешены те же точные пресеты; другие production-конфигурации при заранее назначенном банке по-прежнему отказывают. Маски занятости EPCTL & 0x0F, SDSTAT0 & 0x47; SDRS отдельно не доказывает безопасность. Драйвер проверяет отключение контроллера до смены делителя.

Проверка: холодный старт, закрыть Memory View SDRAM и автоматический просмотр nam_workspace до READY. В cp100fx_sdram_report status=2 ожидается 100000000 Hz, refresh=378; при status=3..8 сохранить весь отчёт (layout, clock, busy, config, timeout, data). При BUSY читать EPCTL/SDSTAT0/SDCTL/SDRRC/PMCTL в Register Browser, ничего не записывать. При data error — offset/expected/observed. При отказе staging=NULL, обычный gain-only может продолжить работу, если внешняя шина не зависла. Для DEV_BOARD штатный режим разрешён владельцем после полного CCES теста; для других плат production flags CP100FX_USE_EXTERNAL_SDRAM=1 + CP100FX_SDRAM_TIMING_VERIFIED=1 только после отдельной квалификации. Холодный SPI boot и оба порядка старта с READY отложены до комплексного теста.

## Проверка после изменений LDF

Из sharc-cces: `python ../tools/check_memory.py Release/cp100fx_sharc.dxe` (elfsyms в PATH), либо `python ../tools/check_memory.py Release/cp100fx_sharc.map.xml`. Для DEV_BOARD Debug/Release/SDRAM с внешней памятью добавить --external; для MONO/STEREO или внутреннего fallback не добавлять. Проверить реальные размеры и секции по MAP; DXE/LDR и stack high-water не следуют из MAP. Не переносить цифры между конфигурациями.

История ранних MAP, шагов диагностики BUSY и старых bring-up чеклистов: [до очистки](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/blob/2cb873db506e95479b39e370740369cdf639d23b/docs/nam/production-memory.md).

## IR reserve (feature/ir-fira)

`cp_ir` maps to internal Block 2 rest, not `cp_dma`. Two coefficient banks (8192 words), ring (4127), outputs (64), one TCB (13): 12396 words plus alignment, approximately 48.4 KiB. Normal runtime NAM staging can coexist by calculation; CCES MAP must confirm `cp_ir_start/limit`, NAM workspace, stack and all section bounds. IR excluded from baked NAM fixture and comparative profile configurations; no change to NAM pool reservations.

DSP2: `cp_spi` contains 1542 32-bit words (6168 bytes) of SPIA body in Block 2 rest, not in `cp_dma`. Calculated coexistence: 12789 NAM workspace + 12396 IR + 1542 SPI = 26727 of 31232 words, 4505 remaining before alignment/other sections. Baked NAM fixture without IR: 12639 + 12789 + 1542 = 26970, 4262 before alignment/other sections. These are not new MAP measurements. Verify cp_spi_start/limit and all reservations; do not extend fixed MODEL pools.

## Shared FX pool (feature/ir-fira)

The shared pool uses two explicitly linked NO_INIT sections, not the general-purpose CRT heap and not the fixed NAM pools. Initial A2-Full budget:

| Region | Source of SRAM | 32-bit words | KiB |
|---|---|---:|---:|
| cp_fx_primary | Block 1 auxiliary heap expansion, mem_block1_heap32 | 5632 | 22 |
| cp_fx_secondary | Block 2 rest, mem_block2_pm32_rest | 3072 | 12 |
| Total | two disjoint regions | 8704 | 34 |

Block 1 had 8192 words reserved/expanded for the CRT heap in the historical MAP; the existing 2048-word minimum reserve is retained. The new primary allocation leaves 2560 words before other data/alignment, of which 2048 are the minimum CRT reserve. Block 2 arithmetic before alignment/other sections: 31232 - 12789 NAM staging - 12396 IR - 1542 SPI - 3072 FX = 1433 words. These are estimates, not the current target MAP. If remaining ordinary data, code/constant placement or alignment does not fit, the linker must fail; do not shrink NAM pools, DMA, minimum heap or stack to force a build. Pool sizes may be revisited after MAP review, especially for IR8192/stereo. No arena is allocated in baked NAM/comparison builds.

Fixed NAM/IR buffers remain in previous sections with individual _LONG alignment; C metadata is in nam_ctx/ir_ctx/gate_ctx. The allocator uses even-word allocation quanta and separate extent descriptors in ordinary internal data. No per-effect fixed bank, no heap calls, no use of SDRAM, no spanning physical banks. Small free gaps coalesce implicitly on release; largest contiguous gap, not total free, determines admission.

After Refresh/Clean and normal DEV_BOARD Release build, run `python3 tools/check_memory.py --external --fx-pool path/to/cp100fx_sharc.map.xml`. Omit --external for internal staging variants. Verify cp_fx_primary_start/limit and cp_fx_secondary_start/limit, cp_ir/cp_spi, NAM workspace, stack and heap bounds. The checker validates pool size/region and primary/CRT heap disjointness; actual input-section overlap is checked in MAP XML. Target compilation, resulting MAP, stack high-water and audio timing still require qualification. [FX slots](../fx-modules.md).

## Full SDRAM qualification (feature/full-sdram, historical diagnostic stage)

DEV_BOARD CCES configuration SDRAM enables CP100FX_SDRAM_TEST=1 and CP100FX_SDRAM_FULL_TEST=1; Debug/Release remain internal until hardware qualification. SPI LDR post-build uses the same loader settings as Release. MT48LC16M16 on MS0 has 8,388,608 normal 32-bit words (32 MiB), address 0x00200000–0x009FFFFF. NAM retains 0x00200000–0x002031FF (12,800 reserved words), the cold span 0x00203200–0x009FFFFF contains 8,375,808 words (33,503,232 bytes). No CRT initialization, stack, heap, ISR buffers or DMA in SDRAM. The cold span has no allocator yet; an eventual foreground owner must partition it. It is returned only after full qualification.

Before audio DMA, initialize the SDC using the existing conservative timing and exact cold-start preset guards, then walk data bits, fill/verify the entire range with two complementary address patterns (including retention delay), and clear it. A failure returns zero available words and prevents NAM external staging. READY is transport readiness, not a memory pass; if the bus itself stalls, software cannot guarantee a report. SYS.MEMORY (80 13) reports the latched result even on failure when transport survives. See [SPI](../spi-control.md). No destructive retest while running. The test can take seconds; paired STM32 startup diagnostic allows 15 s, not a measured duration.

Bench: identify installed D4 speed grade, cold reset, close SDRAM Memory View; build SDRAM, run JTAG and then cold SPI LDR with paired STM32. Expected status=2, tested=8388608, available=8375808, DEV_BOARD SDCLK near 100 MHz if PLL matches; record the actual report and elapsed time. Check NAM loading, MAP, audio timing, and restart paths. MONO uses the same memory part but different CLKIN and unqualified SDC startup; do not enable its production flags until separately verified. STEREO retains legacy. Warm CCES reload is not proof of cold or warm SDRAM safety. Target build and bench checks are pending.

### DEV_BOARD: full-range CCES test, 2026-12-31

Owner reported a successful run after loading the correct SDRAM DXE in CCES; execution reached `control_poll()`. Exact built SHA, reset procedure and elapsed time were not reported. This confirms the full-range CPU read/write startup test on the tested board, not SPI LDR boot, DMA, warm restart or real-time external-memory use.

| Report field | Observed |
| --- | --- |
| status | 2 (READY) |
| pmctl | 0x00C20010 |
| sdclk_hz | 100000000 (calculated by firmware, not a new clock measurement) |
| refresh | 378 |
| control | 0x2C071483 (738661507) |
| sdstat | 0 |
| offset / expected / observed | 0 / 0 / 0 |
| tested_words | 8388608 (32 MiB) |
| epctl_before | 0xF1 |
| sdstat_before | 8 |
| sdctl_before | 0x2B051373 |
| sdrrc_before | 0x000304D8 |

Calculated remaining cold span: 8375808 words after the NAM reservation. At this historical stage regular builds were still disabled. Owner subsequently deferred separate cold SPI LDR boot/telemetry testing (see next section).

## DEV_BOARD normal SDRAM and cold allocator

Owner accepted the full CCES test and deferred separate SPI boot/telemetry qualification to the next integrated bench run. In this stage CCES Debug and Release pass `CP100FX_DEV_SDRAM_DEFAULT=1` to C; on DEV_BOARD this selects external NAM staging and the same full startup test as SDRAM. `CP100FX_USE_EXTERNAL_SDRAM=0` explicitly restores internal staging in those configurations. MONO/STEREO and plain host builds are unchanged; their production guard remains. Exact observed CCES preset acceptance remains restricted to DEV_BOARD, not arbitrary preconfigured or warm SDC. No timing changes. D4 speed grade and actual boot duration are still unrecorded; STM32 already permits 15 s on DEV_BOARD. The previous section describes the earlier diagnostic-only stage.

After `nam_pipeline_memory_init()` and before DMA, `cp100fx_sdram_pool_init()` publishes the qualified free span to the manager. It exposes 8,375,808 32-bit words (33,503,232 octets), from 0x00203200 through 0x009FFFFF inclusive. The NAM reservation is not allocatable; on disabled, partial or failed qualification the capacity is zero. No new LDF payload, static external data or loader records. No effect is migrated yet.

`source/memory/sdram_pool.h` provides `allocate(owner, words)`, `can_replace(owner, words)`, `release(owner)`, `stats(out)` (all prefixed `cp100fx_sdram_pool_`). Nonzero unique owner per allocation, 2-word rounding/alignment, 32 descriptors (96 words plus counters/pointer/report) in SRAM, sorted best-fit, implicit coalescing, no compaction or payload initialization. Requests fail cleanly for zero, duplicates, oversize, fragmented space or descriptor exhaustion. Replacement preflight does not release the old allocation. Caller serializes foreground operations, waits for ISR/DMA retirement before release, initializes payload before publishing, and must measure real-time external accesses before adopting an effect. Init is boot-only. SRAM FX pool, NAM hot data, IR, DMA, stack and heap remain separate.

`cp100fx_sdram_pool_report` is a CCES diagnostic mirror (halt to inspect); fields: capacity_words, used_words, free_words, largest_free_words, allocations, peak_used_words, all in 32-bit words except allocations. At startup expect 8375808 / 0 / 8375808 / 8375808 / 0 / 0 after a full pass. `SYS.MEMORY` remains the immutable qualification report; its available field is total qualified cold capacity, not current allocator free space. Runtime pool statistics are currently local C/CCES only, not a new SPI register. Unreferenced allocate/release functions can be linker-eliminated until a client is integrated. Host regression covers normal DEV_BOARD and SDRAM flags, exact preset, last-word corruption, pool boundaries, coalescing, descriptor exhaustion, disabled variants and startup ordering. CCES build/MAP and combined hardware test remain pending.

Host verification for b578ad8: the exact committed `sdram_pool.c/.h`, `sdram.c/.h`, `memory_guard.h` and `test_sdram_full.c` were reproduced locally and matched by Git blob SHA. GCC C99 -O2 with -Wall -Wextra -Werror -pedantic and UBSan passed both the diagnostic and normal DEV_BOARD full-driver/pool mock tests. Additional isolated pool tests using a mock qualified span passed DEV_BOARD default, diagnostic, MONO, STEREO, explicit internal fallback and plain host. Minimal config/wire/hardware stubs were used because container GitHub DNS was unavailable; this is not a full repository regression, CCES build or new board result.

MAP XML checker additionally rejects any static allocation or altered bounds in the `mem_sdram_free` region when emitted by CCES. This complements the runtime qualification and preserves exclusive pool ownership.

### DEV_BOARD: normal SDRAM and pool startup, 2026-12-31

After the manager implementation, owner reported both CCES diagnostic structures on the target. Exact DXE SHA, configuration, reset procedure, elapsed time and MAP XML were not supplied. Full startup SDRAM test and empty-pool initialization passed; this is not yet a target allocation/release workload test.

| Report field | Observed |
| --- | --- |
| status | 2 (READY) |
| pmctl | 0x00D20010 |
| sdclk_hz | 100000000 (calculated) |
| refresh | 378 |
| control | 0x2C071483 (738661507) |
| sdstat | 0 |
| offset / expected / observed | 0 / 0 / 0 |
| tested_words | 8388608 |
| epctl_before | 0xF1 |
| sdstat_before | 8 |
| sdctl_before | 0x2B051373 |
| sdrrc_before | 0x000304D8 |
| pool.capacity_words | 8375808 |
| pool.used_words | 0 |
| pool.free_words | 8375808 |
| pool.largest_free_words | 8375808 |
| pool.allocations | 0 |
| pool.peak_used_words | 0 |

Both observed PMCTL presets now have successful full-test reports; neither establishes safe warm restart. The entire cold pool is initially contiguous, with no live allocations. The owner deferred separate SPI boot/telemetry testing; integrated audio/NAM, timing, actual allocation consumers, MAP, D4 marking and MONO qualification remain open.


## Owner-approved spatial effect memory policy

Long time/spatial buffers for Early Reflections, Delay and Reverb (including Spring) use the qualified external SDRAM runtime pool. Preserve internal SRAM for NAM weights/history/workspace and existing real-time critical resources. Compact spatial control state, filter/FIR histories and block scratch may remain in SRAM subject to MAP and admission. ER uses two 16,384-word rings (32,768 words / 128 KiB) in TestBench with internal metadata; future production graph ownership and allocation are separate work. Delay/Reverb must follow this external-buffer policy when migrated. Allocate, clear and release in serialized foreground with exclusive ownership or ISR retirement acknowledgement; never allocate, clear large buffers or wait in the ISR. No change to NAM reservation, IR/FIRA memory or compact FX pool. Measure external-access peaks, dual-voice transitions and combined ISR with NAM before admitting any spatial workload. Full startup SDRAM qualification does not establish real-time suitability; other board variants still require their own qualification.
