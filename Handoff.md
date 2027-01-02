# Handoff — feature/virtual-amp-research

Owner task: independent `effect-library/virtual-amp`; NAM/VA exclusive per preset, full amp 30–50% DSP, may share NAM working SRAM. No production, SPI, tone-stack branch or STM32 changes. Start with parameterized 12AX7; later LTP and push-pull EL34/6L6GC.

- [x] Dempwolf published fits and exact derivative, fixed circuit/DC initialization, BE/TR 2x2 nonlinear reference, shared 1D Hermite LUT; host V8 regression (see [README](effect-library/virtual-amp/README.md)).
- [x] LUT size/derivative comparison at target rate and 4x, negative-current diagnostics, static Koren comparator; see [stage 2](effect-library/virtual-amp/STAGE2.md).
- [ ] Run prepared independent ngspice netlists and compare; validate low-plate physical model before selecting physics.
- [ ] C99 float32 bounded solver, alternative LUT/polynomial/WDF, oversampling and audio tests.
- [ ] Standalone SHARC cycles/MAP; then decide production algorithm. No measured target performance yet.
