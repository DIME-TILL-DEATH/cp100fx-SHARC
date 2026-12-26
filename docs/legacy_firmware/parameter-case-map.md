# Legacy MONO nested command tables

> Historical MONO firmware research, not a current implementation guide. Old research source paths, scripts, build commands and test results below describe the original investigation only; those files are not retained in dev. Maintained code and runnable tests: [effect-library](../../sharc-cces/effect-library/README.md). Current decisions: [library-decisions.md](library-decisions.md). Numerical estimates are not target measurements.

2026-12-25. LDR blob 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6. All INIT_L32 records scanned including external SDRAM. For each direct module setter, inspect loaded table base and argument bound/shift guard, then read exactly bounded count of DM pointers. Adjacent tables can share a contiguous list of code pointers: do not infer length solely by scanning until non-code word (notably EQ/EQ_BAND/PREAMP/RFILTER). All entries listed in zero-based order. SW entry labels not original symbols. Some shared cases may require predispatch state; not standalone C ABI functions.

| ID | Name | Setter SW | DM table | Count | SW case entries (in parameter/type order) |
|---:|---|---|---|---:|---|
| 3 | CAB | 126BA9 | B78FB | 6 | 126BC8,126BF3,126BFA,126C01,126C08,126BEC |
| 5 | CHORUS | 12813C | BBEBB | 6 | 128157,128189,128199,1281A9,1281B9,1281E4 |
| 6 | PHASER | 12A17F | E48D6 | 8 | 12A1A4,12A1D2,12A200,12A22F,12A23E,12A266,12A271,12A286 |
| 7 | REVERB | 12B18F | 78267C | 13 | 12B1B3,12B1F9,12B20E,12B24B,12B2CC,12B31B,12B35A,12B395,12B3AC,12B3C8,12B3DD,12B3FD,12B40B |
| 8 | DELAY | 127338 | 77263D | 14 | 12735A,12739C,1273AD,1273F9,127440,127485,127496,1274DB,12751A,12754A,12757F,12758B,12759D,12760C |
| 9 | EQ | 129581 | BD74D | 13 | 1295B1,1295D2,1295DF,1295EC,1295F9,129606,12961A,129651,129671,129719,12973C,129747,129761 |
| 10 | TREMOLO | 12D80E | E4BE2 | 7 | 12D832,12D85C,12D891,12D8DA,12D8E6,12D8F5,12D911 |
| 13 | FLANGER | 1283BD | BCEDF | 8 | 1283E0,12840E,128418,128446,128471,12848A,128499,1284AE |
| 22 | EQ_BAND | 129767 | BD75A | 10 | 12977F,12979D,1297BB,1297DB,1297FB,12981D,12984C,12987B,1298AA,1298D9 |
| 23 | AMP_TYPE | 127A13 | E0029 | 23 | 127A36,127A46,127A5C,127A78,127A94,127AAA,127AC0,127AD6,127AEC,127AF6,127B0C,127B22,127B38,127B4E,127B64,127B7A,127B90,127BA6,127BBC,127BD2,127BE8,127BFE,127C14 |
| 26 | PREAMP | 129905 | BD764 | 6 | 12992B,12993A,12992F,12994D,1299B4,129A40 |
| 29 | COMPRESSOR | 126FA1 | B7E1D | 5 | 126FBF,126FF6,127008,12701A,12702C |
| 30 | RESONANCE_FILTER | 129DD1 | BD770 | 15 | 129DF1,129E1F,129E29,129E33,129E66,129E79,129E8C,129E9F,129EB2,129ED9,129F00,129F13,129F22,129F2C,129F39 |

13 tables/134 pointers including 23 amp-type selections. Counts from immediate bounds or shift guard (PH/FL upper bits checked); not all parameter semantics reconstructed. ID4 indexed enable array B7902; ID11 amp setter, ID17 ER setter, ID28 gate setter, ID31 mute have conditional code rather than an immediately identified nested jump table; deeper tables not excluded. ID7 13 cases versus current MCU reverb_setters.h enum 11 known positions; do not assign unknown11/12 semantics yet.

## MCU positions

Source [accessors](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/tree/dev/src/application/accessors) (chorus_setters.h, phaser_setters.h, flanger_setters.h, eq_setters.h, reverb_setters.h reopened).

- Chorus: mix, rate, width, delay, type, HPF.
- Phaser: mix, rate, center, width, feedback, type, HPF, pre/post. Note wire center=2, width=3, not preset byte order.
- Flanger: mix, LFO, rate, width, delay, feedback, HPF, pre/post.
- EQ: gains0..4, HPF, LPF, presence, master low gain, master mid gain, master mid freq, master high gain, pre/post. EQ_BAND: freq0..4 then Q0..4.
- Reverb: mix,type,time,size,damping,LPF,HPF,detune,diffusion,predelay,tail; additional binary cases11/12 unknown.
- Delay and Tremolo: [Delay](delay-reconstruction.md), [Tremolo](tremolo-reconstruction.md).

Pre/post state: Phaser pos7 case12A286 writes B7997 at12A288, Flanger pos7 case1284AE writes B7998 at1284B0, EQ pos12 case129761 writes B78DA. [Audio dataflow](audio-dataflow.md) establishes first/second selector gates.

Remaining: each case exact argument type and coefficient law, shared preset loader and enable behavior, value bounds and actual consumers. This map is not full reconstruction of 134 cases.

## Stage 4C parameter semantics

[Remaining module controls](remaining-controls.md) maps current MCU positions across CH/FL/PH/EQ/RV/ER/CAB/AMP/PR/GT/CM/RF to recovered equations, raw state or explicit partial/unresolved helper anchors. [AMP bank map](amp-type-tables.md) binds all 23 type selectors to coefficient banks/Flat. Not all 134 nested entries have complete math; no inferred unknown Reverb11/12 names.

Stage4D: [Ultima source comparison](ultima-cross-reference.md) recovers ID29 pos4 as release coefficient (MCU name KNEE), identifies original amp arrays and RV/ER timing tables, supplies six-section tone-stack candidate for ID26. Preserve numeric positions; related source does not redefine CP protocol.
