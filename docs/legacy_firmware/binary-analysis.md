# Первичный бинарный анализ Pangaea_CP100FX_1.ldr

> Historical MONO firmware research, not a current implementation guide. Old research source paths, scripts, build commands and test results below describe the original investigation only; those files are not retained in dev. Maintained code and runnable tests: [effect-library](../../sharc-cces/effect-library/README.md). Current decisions: [library-decisions.md](library-decisions.md). Numerical estimates are not target measurements.

2026-12-25; [источник и границы](README.md). Git blob 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6, размер 178884 (0x2BAC4) bytes. Получен из STM32 GitHub, разобран JavaScript по little-endian словам. Полноценный Ghidra/CCES disassembly и target execution пока не выполнены. Ниже не исходный C.

## Loader stream (BINARY)

Boot kernel: первые 1536 bytes (256 × 48-bit), offset 0x0000–0x05FF. С 0x600 заголовки обычных блоков tag/count/address (по 32-bit little endian). Для tag 1 ZERO_LDATA payload отсутствует; tag 3 INIT_L16 payload округляется до пары short words (4 * ceil(count/2)); tag 4 INIT_L32 payload 4*count. Пройдены все обычные блоки до FINAL_INIT (tag 0) и конец файла без остатка. FINAL_INIT имеет особую структуру, не трактовать его два следующих поля как обычные count/address.

| Tag | Блоков |
|---|---:|
| ZERO_LDATA (1) | 69 |
| INIT_L16 (3) | 11 |
| INIT_L32 (4) | 64 |
| FINAL_INIT (0) | 1 |

| Offset inclusive | Назначение |
|---|---|
| 0x000000–0x0005FF | Boot kernel |
| 0x000600–0x013EF3 | Short-word initialization + zero records |
| 0x013EF4–0x02B4B7 | Normal-word data + zero records, включая external |
| 0x02B4B8–0x02BAC3 | FINAL_INIT (12-byte header + 1536-byte IVT image) |

11 INIT_L16 records дают 39930 инициализированных 16-bit words, не количество инструкций. SW ranges inclusive: 124300–1243E6, 1243F0–124E12, 124E16–124E4A, 124E50–124E6B, 124E70–124E8E, 124E93–124EAE, 124EB3–125459, 12545B–1254D1, 1254D5–126D6C, 126D70–126E74, 126E78–12DF20. Возможны данные внутри области кода; VISA имеет 16/32/48-bit инструкции. Не линейно декодировать все слова как ISA. ISA 0x8C000–0x8C0FF соответствует SW alias 0x124000–0x1242FF (3 short words на инструкцию).

| Адрес | Наблюдение |
|---|---|
| SW 0x12545B | Reset branch destination |
| SW 0x124DC0 | Кандидат ранней CPU/ABI инициализации |
| SW 0x1244AE–0x124AEC | Обёртки прерываний |
| SW 0x124AED, 0x124B0F | Общие участки выхода ISR, гипотеза по структуре |
| DM 0xB200C–0xB2059 | 39 записей по 2 NW с указателями |
| DM 0xB20D0–0xB78CF | INIT_L32 count 0x5800 = 22528 words = 90112 bytes; первые raw words 3F800000 3DCD783E BE123748 3D0DD7DF — похожи на float. Назначение (IR/filter/table) неизвестно. |
| DM 0xC0000, 0xE0000 и далее | Внутренние data records |
| DM 0x660000–0x83A478 | External initialization records, многочисленные zero runs; не считать весь диапазон занятым initialized data |

## IVT (BINARY)

IVT words восстановлены из payload file offset 0x2B4C4; каждая 48-bit instruction — 6 bytes little endian. Absolute unconditional JUMP имеет opcode 0x063E00xxxxxx, delayed JUMP — 0x063E04xxxxxx. В reset vector 0x8C005 — 063E0012545B. P1I vector 0x8C030 в payload содержит 0B3E00000000 (RTI), а FINAL_INIT header bytes 6–11 содержат 063E0412461F, т.е. JUMP (0x12461F) (DB); вероятно loader сохраняет/восстанавливает этот вектор при завершении SPI boot. Проверить по loader kernel/ADI manual, не считать runtime восстановление наблюдавшимся на плате. Не присваивать P1I конкретный runtime источник без PICR.

| Vector | ISA address | SW wrapper target |
|---|---|---|
| EMUI | 8C000 | NOP ×4 |
| RSTI | 8C004 | 12545B |
| IICDI | 8C008 | 1244AE |
| SOVFI | 8C00C | 1244D7 |
| TMZHI | 8C010 | 124500 |
| SPERRI | 8C014 | 124529 |
| BKPI | 8C018 | 124552 |
| reserved | 8C01C | RTI ×4 |
| IRQ2I | 8C020 | 12457B |
| IRQ1I | 8C024 | 1245A4 |
| IRQ0I | 8C028 | 1245CD |
| P0I | 8C02C | 1245F6 |
| P1I | 8C030 | 12461F (saved in header) |
| P2I | 8C034 | 124648 |
| P3I | 8C038 | 124671 |
| P4I | 8C03C | 12469A |
| P5I | 8C040 | 1246C3 |
| P6I | 8C044 | 1246EC |
| P7I | 8C048 | 124715 |
| P8I | 8C04C | 12473E |
| P9I | 8C050 | 124767 |
| P10I | 8C054 | 124790 |
| P11I | 8C058 | 1247B9 |
| P12I | 8C05C | 1247E2 |
| P13I | 8C060 | 12480B |
| P14I | 8C064 | 124834 |
| P15I | 8C068 | 12485D |
| P16I | 8C06C | 124886 |
| P17I | 8C070 | 1248AF |
| P18I | 8C074 | 1248D8 |
| CB7I | 8C078 | 124901 |
| CB15I | 8C07C | 12492A |
| TMZLI | 8C080 | 124953 |
| FIXI | 8C084 | 12497C |
| FLTOI | 8C088 | 1249A5 |
| FLTUI | 8C08C | 1249CE |
| FLTII | 8C090 | 1249F7 |
| EMULI | 8C094 | 124A20 |
| SFT0I | 8C098 | 124A49 |
| SFT1I | 8C09C | 124A72 |
| SFT2I | 8C0A0 | 124A9B |
| SFT3I | 8C0A4 | 124AC4 |

## Runtime dispatch (BINARY + inference)

Типовые wrappers длиной 0x29 SW (82 bytes) отличаются ссылкой на пару NW в DM. Все 39 записей первоначально {0x0012DF03, 0}; 0x12DF03 — кандидат default handler; назначение второго слова не доказано. Схема: IVT → wrapper/context → DM[0xB200C + 2*index] → динамический handler → общий выход/RTI. Вероятно ADI C runtime interrupt dispatcher. Регистрирующая логика обращается к таблице около SW 0x12DB9B. Кандидаты в функцию регистрации/вспомогательные entry: 0x12DB90, 0x12DE7E. Нужно полностью декодировать, не утверждать оригинальное имя interrupt().

Пример raw P3 wrapper at SW 0x124671: `5ffe b23f 0f64 0012 4aed 1708 0000 0000 1064 000b 2022`. P1 ссылается на DM 0xB201E, P3 на 0xB2022, P10 на 0xB2030. Адреса — 16-bit SW и 32-bit NW соответственно.

## Два места регистрации (BINARY + inference)

В startup vicinity обнаружены последовательности, содержащие адреса обработчиков и кодированные interrupt IDs перед CJUMP (0x12DE7E) (DB). Это не исчерпывающий список активных IRQ; искать косвенные вызовы и другие entry points.

| Call SW | Interrupt ID | Vector (index from ID) | Handler SW | Гипотеза |
|---|---|---|---|---|
| 125EAC | 0E00000B | P3I (11) | 125FD0 | Audio processing |
| 125EC1 | 04001012 | P10I (18) | 12549F | Timer / status LED / service |

Raw words перед первым вызовом: `0f08 0012 5fd0 0f04 0e00 000b 1804 0012 de7e`. Перед вторым: `0f08 0012 549f 0f04 0400 1012 1804 0012 de7e`.

0x125FD0 starts `1607 ffff fff0 723f 013f 9d08 0177 ...`; много save-like последовательностей, float constants, hardware-loop-like pattern, global references 0xB7xxx/0xExxxx, I/O reference 0x5000. Кандидат на большой DSP обработчик; фактическая обработка samples, SPORT number, DMA completion, block size и deadline ещё не доказаны.

0x12549F reads/writes 0x1408 and 0x2463; raw words from entry: `1002 0000 1408 023e 0030 0122 1102 0000 1408 1002 0000 2463 ...`. Short ISR; проверить таймер/DAI register definitions в точном ADSP-21489 header, маски битов и связь с LED pins. Не объявлять P3I SPORT1 или P10I таймером до установления PICR/ID encoding и register map. Владелец предполагает main-loop SPI polling и timer LED service, оба требуют подтверждения.

## Следующая работа

Использовать [Ghidra SHARC extension](https://github.com/roblg/ghidra-sharc) (LDR loader, ISA/VISA, compiler conventions). Ограничения SIMD/circular addressing/p-code/delay slots требуют сверки с ISA reference. Если доступен CCES, сверить критичные участки и аппаратные определения. Найти startup→main, SRU/PICR/IMASK и handler registration cross-references, SPI status/RX/TX accesses, все записи таблицы и аудиотракт. Функции обозначать по назначению только после проверки; список candidate addresses — отправная точка. Никаких измерений, тестов или сборки на этом этапе.

## Follow-up 2026-12-25

[Coarse functional map](firmware-map.md) and [feedback/LED analysis](feedback-and-leds.md) refine these initial candidates: foreground SPI polling after the two ISR registrations, short handler timer/DAI LED evidence, large handler call anchors and peripheral initialization windows. Initial guesses above are superseded where newer evidence is more specific. Earlier provisional register names are superseded where confirmed against ADSP-214xx HRM in [audio-link-and-usb](audio-link-and-usb.md) and [feedback-and-leds](feedback-and-leds.md). Full control-flow and IRQ validation still open.

## Follow-up

Boot SPI IRQ enable/clear distinct from runtime. Runtime direct RXS poll and two identified registration/mask paths; external SDRAM DM 660008..660028 contains dispatch table. See [SPI and IRQ](spi-and-interrupts.md) and [command dispatch](command-dispatch.md). These refine earlier hypotheses; complete CFG not yet built.
