# Legacy MONO — audio dataflow anchors (stage 4 discovery, stages 5/6 partial)

> Historical MONO firmware research, not a current implementation guide. Old research source paths, scripts, build commands and test results below describe the original investigation only; those files are not retained in dev. Maintained code and runnable tests: [effect-library](../../sharc-cces/effect-library/README.md). Current decisions: [library-decisions.md](library-decisions.md). Numerical estimates are not target measurements.

2026-12-25. Original LDR blob 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6. Targeted local decode, no complete ISR CFG or execution. Working semantic names supported by MCU command table, state xrefs and processing code. See [Delay](delay-reconstruction.md), [Tremolo](tremolo-reconstruction.md), [parameter cases](parameter-case-map.md). Do not conclude full serial chain merely from increasing SW addresses; out-of-line branch blocks rejoin earlier. Use actual call sites and DM producer/consumer pairs.

## 1. Foreground time-domain processing at nominal 24 kHz

B78E5 modulo2 toggler at126999..1269A8, input/flag stores guarded by parity0 (see Delay). Main 125EEC->12AA5E after clearing B78F1. This is not just coefficient calculation: three effects operate on shared sample pairs.

| SW call | Callee | Input/pointer pair DM | Published output DM | Semantic confidence |
|---|---|---|---|---|
| 12AA64 | 1270AB | D7EA/ED | D7F0/F3 (12AA78/7B) | Delay, confirmed by Delay-specific state |
| 12AABE | 12790D | D7EB/EE | D7F1/F4 (12AA94/97) | ER, B7909 guard12AA6B/82, ER-specific BE7F..85, call127628 |
| 12AAA0 | 12ACB7 | D7EC/EF | D7F2/F5 (12AAAC/B4) | Reverb candidate, wet output + Reverb-state region; full helper state xrefs to complete |

Foreground reads B7909 (ER enable), conditional out-of-line call to ER, zero-output branch otherwise; copies Delay output to additional output buffers and proceeds toward Reverb. Physical output/scheduling, exact resampling, races and missed flag still open. ISR performs filtering and mix from published wet returns. This split may matter for NAM integration; do not change production scheduling solely on legacy evidence.

## 2. Tremolo placement: strong evidence for late/post-time-effects path

| SW | DM / operation |
|---|---|
| 1262E4/E7 | B7E07/B7E06 initialized from B7E05 with gain |
| 126317 | call127CEE (Chorus identified by BBEAE LFO state in callee), receives pointers B7E06/07 |
| 12632C/332 | copy B7E07/06 to D7ED/EA, i.e. Delay input before Tremolo final multiplication |
| 126335..12638F | D7F0 wet return, filter/history/processing, output B7DFC |
| 126398..1263E8 | D7F3 wet return, filter/history/processing, output B7DFD |
| 1263EC..126410 | Delay enable/mix dry gain 78265E; update B7E06/07 |
| 12641C..126432 | sums involving B7DFC/DFD and B7E06/07, store ER input D7EB/EE |
| 126438..126462 | ER return D7F1/F4 processing, B7DFE/DFF |
| 126466..126497 | B7909 ER enable and gain BE83; ER/dry mix writes B7E07/06 |
| 1264B6..1264CF | set deferred flag, sums involving Delay wet/dry, write Reverb inputs D7EC/EF |
| 1264D0..126522 | Reverb returns D7F2/F5 and interpolation/filter paths, B7E00/01 |
| 126526..12655F | B790A Reverb enable branch, gain 80A2F1, sums involving B7E06/07 and wet contributions; B7E06/07 stores in common path |
| 126693..12669A | load B7E06, E4BDF and multiply; output monitor B7B0F |
| 1266BE..1266C5 | load B7E07, E4BE0 and multiply |

Direct Delay input copy precedes final Tremolo gain; no Tremolo multiplier in that input copy. Common late path includes Delay/ER/Reverb return mixing before gain. Strong evidence against owner hypothesis that Tremolo in the ordinary full-effects path precedes DL/ER/RV. Current best interpretation: late Tremolo acting on already mixed audio including wet tails, consistent with GUI order. Not exhaustive: alternate cabinet modes/bypass/tail routes and exact wet/dry sum need full CFG and producer tracing. Do not freeze new pipeline order or assume no other Tremolo gain use until stages5/6 complete.

## 3. Pre/post selector gates

- Phaser: ID6 pos7 writes B7997 (12A288). Audio ISR12618E load; 126191 LEFTZ, SV jump126193->1261A1 skips first slot on zero; if nonzero and enabled B7906, NOT SV jump12619E->1268AB, call129FDB at1268AD, return1261A1. Second slot 1262D4 load same flag; LEFTZ1262DD, NOT SV branch1262E1->1262F8 skips post if nonzero; zero falls into enable test/call129FDB at1267A4. First slot gets stack sample pointer, second B7E06 pointer.
- Flanger: ID13 pos7 writes B7998 (1284B0). First slot1261A1/1261A4 LEFTZ, SV skips to1261B4; enabled branch1261B1->12689F calls128234 at1268A1, rejoin1261B4. Second slot1262F8/1262FB LEFTZ; NOT SV skips at126300->126311; zero enters B7907 check and call128234 at12679A, then rejoin12630B. Confirmed dual placement, nonzero earlier/zero later.
- EQ: ID9 pos12 case129761 writes B78DA. 12617A read + LEFTZ in parallel compute, branch126183 SV skips first filter route; B7904 enable leads to out-of-line EQ candidate1268B6. 126279/12627C read and LEFTZ, SV branch12627F->1267CC selects later branch, otherwise skips that branch. Later filter calls and presence/master EQ separation need more analysis. Evidence supports similar two-position routing, not that every EQ stage moves together.

This supports MCU GUI pre/post ordering for PH/FL and a selectable EQ stage. Exact placement relative to FIR/IR, power amp and all routing modes still unproven, as accelerator scheduling spans ISR sections and pipeline frames. Full chain must be established by dataflow, not labels. Next: map cabinet/IR state and exact dry/processed buffer timing, complete audio ISR CFG, reconcile EQ and master EQ.

## 4. Stages5/6A — hardware FIR and ordinary-route placement

[FIR/IR reconstruction](fir-ir-reconstruction.md) now establishes three actual FIR accelerator descriptors (primary4096, aux4096, amp1024), block24, sample staging B7E02/B7E03 to B7B40/B7B28, and return staging B7B58/B7B70. Early selectable EQ/PH/FL precede Amp/Cab FIR in ordinary route B78D2=0; later slots after these FIR returns. Master/Presence and HPF/LPF separation, alternate cabinet config, dry routing and exact latency remain open. Aux processes evicted primary input samples, outputs summed *0.5*IR volume; effective impulse separation not yet measured. This refines earlier uncertainty about the accelerator, not full CFG closure.

Stage7I: [Delay/Reverb 48k return and wire adapters](time-return.md). Exact 64-word FIR table and held-sample return; cascaded HPF/LPF, dry law, sends and independent Delay wet branch in final mix. Connected ID7/ID8 reference ports, reduced window verification and host PASS4496. Full target scheduler/boot and raw mode/ramp producers remain open.


Stage7J: [ER port / shared time-effect routing](er-port-reconstruction.md). Connected ID17 Mix/Size, FIR-only stereo return, actual disabled-foreground gating, dry/mix and B78D8 ramp. Corrected ER and Reverb send: each input adds both Delay return slots, final sum remains channel-local. Original restricted windows 56 cases max abs error 0. Updated compute model, host test source extended (new host build not run here). No production/NAM/STM32 changes.

Stage7N: [Tremolo complete sample reference](tremolo-reconstruction.md), all3 waveforms and all7 wire controls, ordinary ISR skips disabled phase, gains1, late after DL/ER/RV. 144 original states/1296 comparisons max0 (math helpers abstracted); GCC and ASan/UBSan PASS99498 exact local source copies. Sin and Saw math expensive in C; separate LUT optimization projection. Budget and memory updated. Next RF. Production unchanged.

Stage7O: [Resonance Filter](resonance-filter-reconstruction.md), executable C core LPF/HPF/BPF, LFO Tri/Rand variants, Dyn and Ext, all15 wire controls. 216 original states/3672 comparisons max5.96e-8, 69 random-refresh calls with supplied synthetic RNG words; exact legacy rand sequence unresolved (explicit callback). C host PASS1523 normal and ASan/UBSan, exact local header/test and used dependency helpers; no full repo/target build. Correct Lo freq minimum .001, original negative dry term and signed detector retained. Budget100–180/45–100 C/optimized per frame, RNG refresh extra. Next exact RNG then dynamics/amp/preamp/EQ/Cab integration. No production changes.

Stage7Q: [DF-II cascade and parametric EQ](eq-port-reconstruction.md), exact original state/packing loop 72 states/648 checks and ordinary post-cut route32/416, max0. ID9 gain/cuts/placement and ID22 signed controls, pre/post only moves 5 bands; cuts remain post, post history advances even bypassed. C host test source not yet compiled. Presence/Master/Preamp share DF-II helper, remaining routing/nonlinear/controls to close. [Potential defects](legacy-bugs.md), owner prioritizes algorithm recovery over detailed budget. No production changes.

Stage7S: [Cabinet/PA ordinary route and FIR software exchange](fir-exchange-reconstruction.md). ID11/3 adapters, PA enabled Master→clip→Level→compensation, Flat selects current stage vs delayed FIR; cabinet enabled updates input then dry/wet selects, disabled holds latch. Original exchange8 states/74680 comparisons, route96/288, PCM27, all zero error (accelerator outputs supplied, divide abstracted). C source/test not compiled. Separate chronological IR8192 oracle NOT proven original alignment. FIRA target and alternate routes remain open; no production changes or detailed budget recalculation.

## Final migration pass (2026-12-26)

See [legacy Audio ISR routing](legacy-audio-isr.md) for CAB_CONFIG modes, 64 route cases / 584 checks and explicit remaining limitations. The new fixed framework graph is deliberately not a cycle/bit-exact replica. Sound-relevant analysis complete; use the integration branch for new implementations.
