# Legacy MONO Power Amp coefficient banks

> Historical MONO firmware research, not a current implementation guide. Old research source paths, scripts, build commands and test results below describe the original investigation only; those files are not retained in dev. Maintained code and runnable tests: [effect-library](../../sharc-cces/effect-library/README.md). Current decisions: [library-decisions.md](library-decisions.md). Numerical estimates are not target measurements.

2026-12-25. LDR Git blob 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6. SW 127A13 parameter selects type 0..22 (bound23). All raw DM data read directly from tag4 records. No original symbols or full execution. Names 0..13 from current MONO [GuiModules::createAmpMenu](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/gui/menus/modulesmenu/guimodules.cc); later names not assigned. Current STEREO menu/comments are not proof for MONO binary.

| Type | MONO UI name if present | SW case | Source DM | Destination / action |
|---:|---|---|---|---|
| 0 | PP 6L6 | 127A36 | B20D0 | E44D0, copy loop |
| 1 | PP EL34 | 127A46 | B24D0 | E44D0, copy loop |
| 2 | SE 6L6 | 127A5C | B28D0 | E44D0, 1.5 scaling path (B) |
| 3 | SE EL34 | 127A78 | B2CD0 | E44D0, 1.5 scaling path (B) |
| 4 | AMT TC-3 | 127A94 | B30D0 | E44D0, copy loop |
| 5 | California | 127AAA | B34D0 | E44D0, copy loop |
| 6 | British M | 127AC0 | B38D0 | E44D0, copy loop |
| 7 | British L | 127AD6 | B3CD0 | E44D0, copy loop |
| 8 | Flat | 127AEC | — | B78D6=1, no coefficient copy |
| 9 | Calif mod | 127AF6 | B40D0 | E44D0, copy loop |
| 10 | Calif vint | 127B0C | B44D0 | E44D0, copy loop |
| 11 | PVH PR0RS0 | 127B22 | B48D0 | E44D0, copy loop |
| 12 | PVH PR5RS5 | 127B38 | B4CD0 | E44D0, copy loop |
| 13 | PVH PR8RS7 | 127B4E | B50D0 | E44D0, copy loop |
| 14 | unknown | 127B64 | B54D0 | E44D0, copy loop |
| 15 | unknown | 127B7A | B58D0 | E44D0, copy loop |
| 16 | unknown | 127B90 | B5CD0 | E44D0, copy loop |
| 17 | unknown | 127BA6 | B60D0 | E44D0, copy loop |
| 18 | unknown | 127BBC | B64D0 | E44D0, copy loop |
| 19 | unknown | 127BD2 | B68D0 | E44D0, copy loop |
| 20 | unknown | 127BE8 | B6CD0 | E44D0, copy loop |
| 21 | unknown | 127BFE | B70D0 | E44D0, copy loop |
| 22 | unknown | 127C14 | B74D0 | E44D0, copy loop |

LDR initialized DM B20D0..B78CF count0x5800 = 22528 float32 words = 22*1024 = 88 KiB. Every float finite. Each 1024-word block has an oscillatory/decaying impulse-like shape. Example first four B20D0 words 1,0.100327,-0.142789,0.0346297, tail ~-0.0002. Strong evidence response/FIR coefficient banks, not scalar nonlinear transfer curves. Normal branch loop uses `0C04 0000 0006` and parallel loads/stores; count1024 candidate, exact DAG and accelerator handoff still open. Types2/3 load float1.5 (3FC00000), loop with 1023 candidate count and separate endpoints; do not assume all coefficients scaled identically until delay slots and parallel operands verified. Type8 Flat only sets B78D6, shared setup clears it for normal types.

Raw word comparison across all1024 elements proves two pairs of identical banks: B40D0=B58D0 (types9/15), B54D0=B74D0 (types14/22). 22 banks, at most20 distinct coefficient sequences from these equalities; no claim other pairs exhaustively compared. Do not deduplicate automatically; retain original type IDs and state semantics. Source blobs not republished in this stage. Reproducible extraction: parse LDR tag4 DM records, copy range B20D0+i*0x400 through +0x3FF for i0..21, compare uint32 words rather than formatted float strings.

Destination E44D0 is contiguous with data used around E44B8/E44D0 in audio initialization. Related setup127C2A writes E0000/E000E/E001C descriptors and IOP501C/5000; full accelerator descriptor semantics still need exact register decode. This is not yet a complete Amp algorithm; nonlinear Master processing, cabinet/amp response separation and actual FIR scheduling remain open. No user IR or production memory changes.

## Stage 4D — Ultima U2 exact match

[Cross-reference](ultima-cross-reference.md#1-exact-data-comparisons--performed-on-actual-repositories): all14 U2 128-tap arrays match first128 words of corresponding CP 1024-word banks (1792/1792 words bit-exact). U2 array mes_vint maps to CP9/15 and mes_mod to CP10; CP GUI labels retained. Pr9_Re8_5150 maps CP14/22, previously unknown names (coefficient identity, not proof of UI label). Keep CP 1024 taps and original order; U2 reverses coefficients for CMSIS, Flat selector differs. Strong nonlinear clip fingerprint match in CP ISR1261D8/126592 and high branches126724/126812; see cross-reference section5. No direct source imports or coefficient republishing.

## Stages5/6A — active accelerator use

[FIR/IR reconstruction](fir-ir-reconstruction.md) confirms E44D0..E48CF as 1024-coefficient FIR channel B, descriptor E000E and 1047-word input ring E40A0, 24-sample output E44B8. Amp sample published B7E02, staged B7B40, prior result B7DF4. Independent of two 4096-tap cabinet channels. Actual sample impulse alignment, Flat and alternate dry route latency and exact type2/3 coefficient scaling remain open. No target execution.

Stage7R: [Preamp nonlinear and Amp bank selection](preamp-port-reconstruction.md): six DF-II sections in memory order, input Gain, asymmetric clipping (positive .21697 / negative -.7117 threshold), output Volume and monitor; 84 original states/168 comparisons max0 (division abstracted), ID26 adapter. All23 ID23 bank cases checked including 2048 scaled words (types2/3 all1.5) and Flat no-copy; 23552 word comparisons exact. C test source not compiled. PA/cab full route, Master/Presence, exact RNG remain open. Rough Preamp135–300/55–120 cycles, no detailed budget recalculation.

Stage7S: [Cabinet/PA ordinary route and FIR software exchange](fir-exchange-reconstruction.md). ID11/3 adapters, PA enabled Master→clip→Level→compensation, Flat selects current stage vs delayed FIR; cabinet enabled updates input then dry/wet selects, disabled holds latch. Original exchange8 states/74680 comparisons, route96/288, PCM27, all zero error (accelerator outputs supplied, divide abstracted). C source/test not compiled. Separate chronological IR8192 oracle NOT proven original alignment. FIRA target and alternate routes remain open; no production changes or detailed budget recalculation.

Stage8A: exact original 22x1024 raw coefficient words now available as generated C99 hex float data in `legacy_amp_banks.c`, reproducible pinned-LDR extraction, all 22528 word round-trips verified. Built-in selector uses existing type2/3 scaling and Flat logic. This supersedes historical non-republication statements; no production inclusion or hardware FIR alignment claim. [Source completion](source-completion.md).
