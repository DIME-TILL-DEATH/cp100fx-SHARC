# Legacy processing modules — reconstruction workspace

Рабочая область ветки `legacy-firmware-analysis` для восстановления оригинального MONO DSP по LDR. План и evidence: [docs/legacy_firmware](../../../docs/legacy_firmware/README.md).

Частичные референсы: [legacy_tremolo_control.h](legacy_tremolo_control.h), четыре формулы управляющих коэффициентов (Intensity с предварительно идентифицированным sqrt helper). [Доказательства и host test](../../../docs/legacy_firmware/tremolo-reconstruction.md). Это не полный аудиомодуль; waveforms, state machine и target equivalence открыты. Заголовок не включён в production, тест в sharc-cces/tests исключён из CCES source entries. Каждый добавляемый модуль должен ссылаться на соответствующую запись исследования, blob LDR, SW/DM addresses, идентификаторы параметров, подтверждённые и предполагаемые детали. Сохранять алгоритм и численную семантику оригинала насколько возможно; не выдавать псевдокод за точный исходник. Не включать реконструкции автоматически в Debug/Release/SDRAM, не менять NAM или существующий audio pipeline. Вначале независимые reference/host checks, затем отдельная согласованная интеграция.

[legacy_delay_control.h](legacy_delay_control.h): Delay mix/feedback/pan/filter frequency arguments/modulation/time laws and host checks. [Evidence](../../../docs/legacy_firmware/delay-reconstruction.md). No ring buffer, filtering, full DSP effect, exact float helper or target equivalence; no production includes.

[legacy_remaining_controls.h](legacy_remaining_controls.h): isolated algebraic subset of remaining module parameter laws (common mix/volume, Flanger, Phaser, EQ, Reverb, ER, Amp/Preamp, Gate/Compressor, RF). [Evidence and limitations](../../../docs/legacy_firmware/remaining-controls.md). Host test PASS 4862 checks; no complete effect, original math helper emulation or production integration.

[legacy_filter_dynamics.h](legacy_filter_dynamics.h): first-order LPF/HPF, Gate state and coefficients, Compressor Ratio/Attack/Release controls, independently authored from source-assisted reconstruction. [Evidence, differences and host test](../../../docs/legacy_firmware/ultima-cross-reference.md). Host PASS 18070 checks; exact U2 data comparisons separate. Not a complete or target-equivalent DSP implementation.

[legacy_biquad_dynamics.h](legacy_biquad_dynamics.h): mathematical peaking/shelf, six Preamp tone arguments, peaking-specific SHARC packing, compressor recurrence/makeup and static clip reference. [Evidence](../../../docs/legacy_firmware/biquad-dynamics-reconstruction.md). Actual host PASS25640 checks. No target/legacy execution or production integration.

[legacy_modulation_er.h](legacy_modulation_er.h): FL/PH source-assisted sample cores, ER 30-tap network and wrapper. [Evidence](../../../docs/legacy_firmware/modulation-er-reconstruction.md). Host PASS3935; ER limited original-instruction comparison separately reproducible via tests/legacy/verify_er.mjs. No target execution or production integration.

[legacy_delay_core.h](legacy_delay_core.h): explicit-position Delay sample core, default corrected HPF→LPF feedback, diagnostic original overwrite. [Evidence/tests](../../../docs/legacy_firmware/delay-core-reconstruction.md). Host PASS34536 normal + ASan/UBSan, restricted original window 40 cases with abstract modulo. No production integration or complete phase/tail wrapper.

Reverb Stage7D: executable mathematical references for types1..6 in [verify_reverb.mjs](../../tests/legacy/verify_reverb.mjs), original-window interpreter and [C regression fixtures](../../tests/legacy/legacy_reverb_fixtures.h). [Evidence](../../../docs/legacy_firmware/reverb-reconstruction.md). Six modes compared on66 synthetic states; complete C kernels and Default type0 still to implement. No production includes.

[legacy_reverb_core.h](legacy_reverb_core.h): six Reverb mode C kernels, layout and Spring Time. [Evidence/tests](../../../docs/legacy_firmware/reverb-reconstruction.md). Host PASS11797275 normal/ASan+UBSan; original single-tick fixtures and 1024-tick/mode aggregate checks; long host impulses. Type0 and outer wrapper not implemented.

[legacy_reverb_default.h](legacy_reverb_default.h): type0 dual feedback route, 16 comb and8 diffuser lines, short input delay, explicit valid lengths/gains. [Evidence/tests](../../../docs/legacy_firmware/reverb-default-reconstruction.md), host PASS2290616 normal+ASan/UBSan, restricted original single/sequential comparison. Original coefficient initialization and shared wrapper open.

[legacy_reverb_io.h](legacy_reverb_io.h): shared Reverb PreDelay and types1..6 post-core phase/cursor helper. [Evidence/tests](../../../docs/legacy_firmware/reverb-reconstruction.md), original window checks and C PASS983336 normal+ASan/UBSan. Full wet/tails/mode changes remain open.

[legacy_time_runtime.h](legacy_time_runtime.h): integrated research half-rate Delay (corrected feedback), all seven Reverb cores, Default control geometry and negative gains, time hold and fade transitions. [Evidence/tests](../../../docs/legacy_firmware/time-runtime.md), reduced original-window checks, host PASS461249 normal+ASan/UBSan. 48k ISR return/send, full adapter and target still open.

[Compute budget](../../../docs/legacy_firmware/compute-budget.md): mandatory cost estimate for every new/updated module, current C vs optimized SHARC target, normalized cycles/frame48k. Distinguish measured from estimated and include memory/accelerator/transition constraints. Existing connected DL/RV ports, ER and other partial kernels costed separately; no new production integration.

Stage7J: [ER port and send correction](../../../docs/legacy_firmware/er-port-reconstruction.md), legacy_time_ports.h. ID17 Mix/Size, FIR-only return, gating/mix/ramp, shared ER/RV cross-add. Original windows pass; new C test not yet compiled.
Stage7K: [FL/PH wire ports](../../../docs/legacy_firmware/modulation-port-reconstruction.md), original restricted sample checks PASS, ID13/6 adapters, no new C build or ISR integration.

Stage7L: [Chorus normal modes](chorus-reconstruction.md). Four of six wire modes (internal1..4), exact restricted original sample comparisons 24 states / 49152 ring cells, 108 type-dependent control comparisons with normalization inputs explicit. C reference and test source added, new C build not run here. Detune/MidSide Dub remain open. Budget and SDRAM allowance updated. Later split header-only references into module-specific .c/.h without changing math, per owner.

Stage7M: [Chorus completion](chorus-reconstruction.md#stage7m--completion-of-detune-and-midside-dub), all six modes C reference. Detune four weighted interpolated taps and read-only sqrt window; MidSide fixed cascade and retained C0061 offset. 44 original sample states, 114688 ring/window cells, 108 controls, 2048 startup window values, zero error for compared states. C host source extended, not compiled here. Budget updated; no production/target changes. Next Tremolo/RF.
