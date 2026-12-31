# Pitch / octave / ADT standalone research

Scope: four effects, independent caller-owned C instances, no production ISR, NAM, SPI, slots or UI changes. 48 kHz nominal; DEV_BOARD actual 48828.125 Hz, 32 frames. Use measured core_hz and budget_cycles. At 400 MHz DEV_BOARD budget 262144 cycles/block, octave limit floor(0.05 * budget)=13107 cycles/block (~409.6 cycles/sample); at 48 kHz ~416.7 cycles/sample. Peak including both voices, not merely average. Maintain full-chain margin per docs/nam/audio-isr.md.

| Effect | Initial design | Status |
|---|---|---|
| Classic Pitch Shift | Two read heads, one ring, complementary crossfade; fixed and expression ratio | C prototype, not qualified |
| Poly Pitch Shift | Short signal-adaptive time-domain overlap (BACF/SOLA), compare multiband alternatives only if latency is acceptable | Research |
| Poly Octaver | ERB complex filter bank, ±1 octave, Dry/Down/Up, both voices ≤5% | Research |
| ADT | Mono L to stereo after NAM/IR; one delayed voice, random aperiodic drift, no second NAM | C prototype, not qualified |

## Classic and Whammy
ADI ADSP-21065L Audio Tutorial sections 3.3.2.4–5 (pp. 71–74 onwards): https://www.analog.com/media/en/technical-documentation/application-notes/21065L_Audio_Tutorial.pdf . ADI detune example is fixed-point assembly with timer and two buffers; ADI explicitly describes amplitude warble at large shifts. Direct redistribution terms not established. The prototype is original floating-point C following the mathematical two-head method, not copied assembly. Reuse an official licensed assembly version if one is located, otherwise optimize the C kernel / DAG only after measurements. One shared history, normalized phase increments (1-r)/span, complementary cubic window, linear interpolation, no timer or runtime transcendentals in sample loop. At ±24 st and near unity artifacts and aliasing need testing: the prototype has no anti-alias filter yet. Fixed 192-sample sweep plus 2-sample guard, max wet tap age 194 samples (4.04 ms at 48k); this bounds tap history, NOT measured perceptual or device latency. Longer diagnostic windows may be evaluated only outside the acceptance mode. Near unity smoothly blends to direct. Control range ±24 semitones, target set in cents or expression heel/toe. No reset on pedal updates. Control updates serialized; no concurrency guarantees.

Target additional wet latency ≤5 ms across notes and chords, record full ADC-to-DAC latency separately; if total 5 ms is required subtract codec/DMA/base processing. Measure attacks, harmonics and sweeps, not just impulse peak. Very short windows may destroy low E (12.1 ms period); classic character acceptable only after listening, poly mode must not pretend to meet latency if it cannot. Test ±2/7/12/24 st, unity crossing, rapid expression, palm mute and drop tuning. No long-latency waveod mode as default.

## Octave source and reviews
- https://github.com/schult/terrarium-poly-octave — candidate to inspect and pin; verify license before importing. Complex IIR bank, compare full-rate and decimated subbands; evaluate reducing bands and dropping -2. Do not equate group delay with zero.
- https://forum.pedalpcb.com/threads/terrarium-polyphonic-octaves-code-demo.23453/ — demos and positive port reports, metallic ping on percussive attacks; author found arbitrary pitch branch too expensive on Daisy without decimation.
- https://forum.pedalpcb.com/threads/deeptronics-fog.26864/ — subjective tracking faster than POG.
- https://forum.pedalpcb.com/threads/pedalpcb-organ-donor-eqd-organizer.30957/ — Dec 8 2026 direct user comparison to POG/Micro POG, prefers responsiveness, slightly prefers POG timbre, uses 3-knob variant without -2. Same reviewer as FOG thread, not independent samples.
- https://github.com/zxmarcos/waveod — alternate research reference, reject long latency for primary pitch path; FFT peaks need qualification.
- https://github.com/cycfi/q — BACF/SOLA candidate; check actual code, version/license, bit-count costs and chord error. No promise of ≤5 ms polyphonic processing.

Measure both octave voices enabled, silence, low notes, transients, dense chords; report peak cycles, filter group delay vs frequency, PM and DM. SIMD across adjacent bands, low-band multirate only after alias and group-delay check. Controls only Dry/Down/Up initially.

## ADT
Mono L in, L/R out; no stereo input or second NAM. Single delayed voice on R blended against dry; adjustable tightness (base delay 10–26 ms, drift amount 0.5–2.5 ms) and wet level; L remains direct. Delay velocity limited to ~0.008 samples/sample (~14 cents). Aperiodic targets, no periodic LFO. No claim of Mimiq parity; evaluate mono fold-down, attack/tone variation and possible second delayed voice only if useful. Ring 2048 floats. Initial history is zero-filled; warmup/fade behavior needs listening. Explicit reset outside processing, disabled state returns direct dual mono. Input and output planes must be distinct; finite input as in fx.h.

## Verification
`make -C effect-library/pitch test` and `make -C effect-library/pitch sanitize`. Host smoke/regression tests only: separate instances, block partition, sine frequency selectivity, bounded output, expression changes and bypass; ADT mono/stereo and determinism. No guitar DI audio or target timings yet. CCES qualification and optimized assembly are subsequent stages; no firmware build flags or adapters. Next: host CI, DI listening fixtures, anti-alias and window experiments, candidate octave port, cycle benchmark harness. Keep new state within actual allocator and PM budget before integration.
