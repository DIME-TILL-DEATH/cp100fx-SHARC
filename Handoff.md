# Handoff — feature/tonestack-research

Owner task: complete isolated Tone Stack/Gain investigation in effect-library/tonestack; no NAM, CCES project, SPI, STM32, preset or production chain changes. Base dev 4b4910a. Modes None (default), Linear Pre/Post, Marshall Post, Fender/Mark Pre. B/M/T/Gain integer 0..20, display /2, manual capture defaults 10; no automatic metadata, presence or depth.

## Ordered work
- [x] Initial circuit models, independent nodal oracle, SOS/TPT fixed-parameter comparison (see [research](effect-library/tonestack/README.md)).
- [ ] Frequency-selective inverse regularization; verify full-band boost and extreme reference settings, preserve unguarded behavior when safe.
- [ ] Port coefficient preparation to C99; compare against oracle for both sample rates and all settings, optimize mono SOS/TPT.
- [ ] Linear Pre/Post and relative Gain; explicit neutral bypass and smooth transitions without unstable coefficient interpolation.
- [ ] Standalone host regression: frequency/impulse/noise, extreme settings, instance isolation, partition invariance, transitions, sanitizers; prepare benchmark for target.
- [ ] Compare paired real NAM profiles and fit Gain (blocked on matched captures / DI); decide correction and PRE/POST from evidence.
- [ ] CCES/ADSP-21489 cycle and memory measurement (requires owner's target environment); choose implementation, review before integration.

Keep Handoff current; detailed assumptions/results in research README, not here. No claims of target or real-capture validation until executed.
