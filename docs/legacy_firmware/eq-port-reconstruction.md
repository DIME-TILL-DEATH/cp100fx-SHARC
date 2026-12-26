# Stage7Q — shared DF-II cascade and parametric EQ

> Historical MONO firmware research, not a current implementation guide. Old research source paths, scripts, build commands and test results below describe the original investigation only; those files are not retained in dev. Maintained code and runnable tests: [effect-library](../../sharc-cces/effect-library/README.md). Current decisions: [library-decisions.md](library-decisions.md). Numerical estimates are not target measurements.

Pinned MONO LDR 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6. C reference (historical reference; not retained in dev: `../../sharc-cces/source/legacy_modules/legacy_eq_port.h`), no production integration. Prior coefficient algebra [biquad/dynamics](biquad-dynamics-reconstruction.md) remains source-assisted: new verification is sample recurrence and ordinary post-cut routing, not all original coefficient generator internals.

## Shared original cascade SW1253F6

The actual kernel at12540D..125423 is canonical Direct Form II, not previous mathematically equivalent Direct Form I. DM state per section is {w2,w1}; PM coefficient memory {b2,b1,b0,signed a2,signed a1}; I13 starts at coeff+3, I4 state. The parallel operations read pre-instruction values. Read w2/a2, w1/a1, write w1 over old w2, then compute:
```c
w = (x + w2*a2) + w1*a1;
y = (w2*b2 + w1*b1) + w*b0;
w2 = w1;
w1 = w;
```
At125412 multiply w2*a2;125415 multiply w1*a1 + store w1;125418 sum x+w2*a2 and multiply w2*b2;12541B add w1*a1 and multiply w1*b1, PM immediate postmodify reads b0 and advances6 to next a2;12541E stores new w and multiplies w*b0;125421 sum final and prefetch next state/a2. Last prefetch reads one word beyond logical state/coeff array (provided sentinel in test); reference avoids unused read. Single-section path skips loop setup but same one body; test explicitly enters one-iteration body. Exact arithmetic grouping verified, no FMA or 40-bit target claim. Local PM-immediate opcode override (0x6B7E...) corrects previously unsupported PM immediate access only in this test, does not retroactively validate entire interpreter.

Consumers confirmed by direct call anchors:
- Five-band parametric EQ: C0076..C008E, state BD788..BD791, pre call1268BE and post1267D6, shared states.
- Presence: C0090 group, one section calls126713 (late B7E06) /1267BC (B7E05).
- Master: C0096..C00A4, three sections, BD7A8,1267EF. Additional Master-related bank D7A0 at other callsites to trace.
- Preamp: C00A6..C00C3, six sections, BD7B8,12683C. Exact nonlinear and placement branches still open.

## Ordinary EQ pre/post

Pre nonzero B78DA and enabled B7904: run five bands on early stack sample before amp/cab. When zero, earlier branch skipped. At126252 write post-master sample B7E05 and update HPF x/y (B7BBA/BB, B7BBE/BF), coefficients C004C..4E. 12627F zero selector unconditionally calls five-band cascade1267CC..1267E0, including disabled EQ. Nonzero selector skips cascade here. Then LPF C0048..4A, histories B7BB8/B9, B7BBC/BD. Output B7E05 overwritten only when B7904 enabled. Thus pre/post only moves five bands, cuts stay after cabinet/master on ordinary route. Both cut histories always advance; post bank advances even in bypass; pre bank freezes in bypass. Not a new product routing requirement. Alternate routes and other master/Presence branches unresolved. Potential asymmetry documented in [bug register](legacy-bugs.md).

ID9 gain0..4, HPF5, LPF6, Pre/Post12; ID22 frequency0..4 and Q5..9 signed byte. Existing control/coefficient formulas reused, safe reference init neutral (not original preset). Reference rejects nonphysical hz/Q and invalid enum/GUI gain; not proven original validation. ID9 positions7..11 intentionally separate Presence/Master, not claimed implemented by this parametric EQ port.

## Verification

verify_biquad_cascade.mjs (historical reference; not retained in dev: `../../sharc-cces/tests/legacy/verify_biquad_cascade.mjs`) executed against actual pinned LDR. 72 states / 648 return/state/sentinel checks, max0, one through six sections, synthetic coefficients/state, 8–38 interpreted instructions. 32 ordinary post states /416 comparisons, max0, 4 enable/placement cases x8 samples; branch/call at12627F modeled with original restricted cascade loop, ABI/return shortened. No complete ISR simulation. C host test source test_legacy_eq_port.c (historical reference; not retained in dev: `../../sharc-cces/tests/test_legacy_eq_port.c`) added; not compiled in this pass. Prior C DF-I reference kept for mathematical comparison; use DF-II for new tone ports. Existing estimate110–200 C /45–85 optimized cycles/frame for 5 biquads and two cuts (rough, no target profiling); shared cascade one section roughly18–32/7–13. Per owner, postpone detailed slot model recalculation. Next Master/Presence, Preamp nonlinear, PA and Cabinet, exact RF RNG. No production changes.
