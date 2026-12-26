> **Historical evidence only.** The integration experiment mentioned below was rejected by the owner; no graph or ISR changes were imported into dev. The evidence on legacy branch predicates remains useful. Current implementation is the standalone library.

# Legacy MONO Audio ISR — routing closure for sonic migration

Original pinned LDR blob `8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6`; earlier evidence [audio-dataflow](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/blob/a3fd07bc668996d52eee7be0fbe5ac38550f416f/docs/legacy_firmware/audio-dataflow.md), [FIR exchange](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/blob/a3fd07bc668996d52eee7be0fbe5ac38550f416f/docs/legacy_firmware/fir-exchange-reconstruction.md), [Master/Presence](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/blob/a3fd07bc668996d52eee7be0fbe5ac38550f416f/docs/legacy_firmware/master-presence-reconstruction.md). Owner now prioritizes sound and improvements, not original bit-exact execution or legacy scheduler replication.

## Additional branch reconstruction

ID27 entry125C36 writes B78D2. STM32 System::CAB_SIM_CONFIG is sent as parameter byte; CAB_CONFIG_STEREO=2 selects a separate stereo LDR on MONO hardware (STM32 src/application/{system.cc,modules.h,periphery/sharc.cc}). Do not name other raw modes without verified GUI mapping. SW1261BE reads B78D2, COMP against2, LT→1261CE; otherwise compare3, NE→126213. Early PA therefore mode<2 or mode3. 126213/216 test mode, branch12621B skips early Cabinet for nonzero mode. Early Presence predicate1262B1..1262D3 mode<2 or BTGL bit2 yields zero (mode4); then B7904 EQ OR B7902 PA enables shared shelf at1267BC (C0090, BD7A0). 
After spatial mix (12655B/5E), late branch12656B..12660E: mode0 skips; PA enable and (mode4 via BTGL or mode5 via COMP) selects identical nonlinear/Flat/FIR-return sequence at12658D..1265C7; Cabinet enabled at1265CB updates latch and B78EF chooses dry/previous FIR output into B7E06; mode3 or5 and EQ OR PA enabled selects late Presence call126713. Late route operates B7E06, not demonstrated symmetric B7E07 routing; preserve this distinction rather than inventing stereo behavior. Mode2 raw in MONO is not proof of actual stereo behavior.

| Raw config | Power Amp | Cabinet | Presence |
|---:|---|---|---|
|0|Early|Early|Early|
|1|Early|Late|Early|
|2|Skipped|Late|Skipped|
|3|Early|Late|Late|
|4|Late|Late|Early|
|5|Late|Late|Late|
|6,7|Skipped|Late|Skipped|

Table assumes enables; PA conditional B7902, Cab B7903, Presence EQ OR PA. Early=before Chorus/time returns, late=after spatial returns; does not imply all early stages are adjacent. Master B7910 branch12624E→1267E5 uses three sections C0096/BD7A8, returns B7E05 before post cuts/parametric bank. EQ PRE moves only five bands in old ISR, PH/FL two placement gates, late Tremolo call and gains after time mix (126693 and1266BE); no evidence that Tremolo feeds DL. Early RF→Gate detector→conditional CM→Gate gain, PR before selectable PA/Cab. PA input latch B7E02 and Cab B7E03 feed unconditional 24-frame FIR exchange; old disabled latches may hold prior values. Output gain/fade variables B7B0D, B78DF/B78E0, and legacy soft clip at12669A..1266E2; indicator/monitor selection1266EA and final sample conversion/routing126949 onward. We retain soft clip as optional sonic comparison, not replicate historical master/mute/monitor timing.

Verifier `node sharc-cces/tests/fx/verify_legacy_route.mjs <MONO LDR>`: executed 64 mode/enable cases, 584 opcode/branch-target checks, no mismatch. Restricted symbolic control flow, not full instruction or DMA/FIRA simulator. Evidence resolves alternate PA/Cab/Presence placement needed for design. Full raw values outside known UI, exact gain-ramp semantics/monitor mux, tuner path and clock/IRQ details remain historical research limits. Do not call all original ISR instructions decoded. FIRA hardware alignment requires board impulse; no exact scheduler/bit parity goal.

## Migration decision

Use existing 32-frame SPORT/DMA callback and one non-nested ISR from feature/dsp-module-framework. Fixed graph, no legacy B78D2 routing or output mux copied into production; all restored sound cores exposed through module descriptors or selectable slots. Host profile for audition and integration; Gate and compact PRE/POST target opt-in candidates. See [integration](../../sharc-cces/effect-library/README.md). Future new preset ABI/transition management and resource admission separate; no protocol or clock change.
