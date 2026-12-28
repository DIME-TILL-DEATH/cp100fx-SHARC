# Potential legacy algorithm defects and compatibility decisions

> Historical MONO firmware research, not a current implementation guide. Old research source paths, scripts, build commands and test results below describe the original investigation only; those files are not retained in dev. Maintained code and runnable tests: [effect-library](../../sharc-cces/effect-library/README.md). Current decisions: [library-decisions.md](library-decisions.md). Numerical estimates are not target measurements.

Original MONO LDR 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6. Owner decision 2026-12-26: prioritize algorithm reconstruction, preserve original behavior by default, collect questionable behavior for a later explicit fix/qualification stage. A verified behavior is not automatically an audible defect. No automatic changes to production, NAM, STM32 or the original image. Only the previously approved Delay correction is applied in the primary reference.

| ID | Module | Evidence / observed behavior | Disposition |
|---|---|---|---|
| LEG-001 | Delay | Feedback LPF overwrites HPF result instead of cascade; [evidence](delay-core-reconstruction.md) | Owner approved HPF→LPF in primary reference; original diagnostic retained; target qualification pending |
| LEG-002 | Noise Gate | SW126E83..126E9C detector resets to zero when abs(input) <= previous detector, including equality. Can alternate zero/nonzero on steady input; [720-state check](dynamics-port-reconstruction.md) | Potential bug; preserve until detector/envelope redesign explicitly approved |
| LEG-003 | Noise Gate | SW126F0F..126F2D subtracts decay before retrigger; if detector>=threshold, enters opening with unclamped negative gain. Example .005-.02=-.015, subsequent attack may need multiple frames to recover. 14 synthetic negative states in 720-case check. | Potential bug; candidate clamp to zero before retrigger, no change now |
| LEG-004 | Chorus MidSide Dub | Retained C0061 from previous LFO mode determines effective delay; [evidence](chorus-reconstruction.md#stage7m--completion-of-detune-and-midside-dub) | Review preset/type-order dependency; preserve |
| LEG-005 | Tremolo | Sawtooth writes exponent into Square threshold state; type change without Mod rewrite retains it. [Evidence](tremolo-reconstruction.md#stage7n--complete-samplecontrol-reference) | Review type setter reset/recompute, preserve |
| LEG-006 | Tremolo | Fixed .01 gain increment/decrement can overshoot target and oscillate; depth0 target1.5, not unity. | Review separately; may be intentional gain law; preserve |
| LEG-007 | Resonance Filter | Signed envelope input, negative half-dry mix, upper-only detector clamp; [evidence](resonance-filter-reconstruction.md) | Unusual behavior, not confirmed defects; listen/stability-test before deciding |
| LEG-008 | EQ | PRE five bands freeze when disabled; POST five bands and HPF/LPF histories advance during bypass. [Evidence](eq-port-reconstruction.md) | Possible state transition asymmetry; not necessarily bug. Preserve |

For each proposed correction keep original regression fixture, document behavioral difference, obtain owner decision before changing primary reference (unless already approved), then perform audible/target tests. No automatic correction merely because standard textbook implementation differs.

LEG-009 — PA/Cab disabled input latch holds last value (ordinary route), while FIR exchange may continue consuming captured held samples. Potential stale history on re-enable, actual transient/tails unproven. Preserve; investigate with integrated impulse and bypass/re-enable test. [Evidence](fir-exchange-reconstruction.md).

## Current library disposition (2026-12-26)

LEG-001 corrected HPF→LPF; LEG-002/003 replaced gate detector and clamped gain; LEG-004 deterministic MidSide Dub and mode rate; LEG-005/006 corrected Tremolo state/smoother, original gain law retained; LEG-007 remains for listening; LEG-008 historical placement removed, independent EQ; LEG-009 no historical routing latch in standalone library. These are source/host claims, not acoustic or target validation. See [library](../../sharc-cces/effect-library/README.md).
