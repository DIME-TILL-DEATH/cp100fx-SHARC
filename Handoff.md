# Handoff — feature/tonestack-research

Owner task: isolated Tone Stack/Gain investigation in effect-library/tonestack; no NAM, CCES project, SPI, STM32, preset or production chain changes. Base dev 4b4910a. Modes None (default), Linear Pre/Post, Marshall Post, Fender/Mark Pre. B/M/T/Gain integer 0..20, display /2, manual capture defaults 10; no automatic metadata, presence or depth.

## Ordered work
- [x] Initial circuit models, independent nodal oracle, SOS/TPT fixed-parameter comparison.
- [x] Spectral-factor inverse regularization and full-band bound; extreme cases remain approximate, compare with real audio.
- [x] C99 coefficient preparation, mono SOS/TPT, interstage scaling; both sample rates, rounded coefficient bounds.
- [x] Linear Pre/Post and relative Gain, neutral bypass and one-history ramped switching. Frequencies, slope, limits and transition method are experimental.
- [x] Host regression (full + ASan/UBSan passed); standalone CCES benchmark prepared. See [research notes and exact test commands](effect-library/tonestack/README.md).
- [ ] Compare paired real NAM profiles and fit Gain (blocked on matched captures / DI); decide correction and PRE/POST from evidence; joint PRE gain headroom and audible transitions.
- [ ] CCES/ADSP-21489 cycle/stack/MAP measurement (requires owner's target environment); choose implementation, review before integration.

Keep Handoff current; detailed assumptions/results in research README, not here. No claims of target or real-capture validation until executed.
