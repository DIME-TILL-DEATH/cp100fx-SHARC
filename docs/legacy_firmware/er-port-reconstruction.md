# Stage7J — Early Reflections port and time-effect routing refinement

> Historical MONO firmware research, not a current implementation guide. Old research source paths, scripts, build commands and test results below describe the original investigation only; those files are not retained in dev. Maintained code and runnable tests: [effect-library](../../sharc-cces/effect-library/README.md). Current decisions: [library-decisions.md](library-decisions.md). Numerical estimates are not target measurements.

Pinned MONO LDR 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6. Completes the semantic ER port based on the previously compared [core](modulation-er-reconstruction.md). No new production include or CCES project changes.

## Control and routing

ID17 pos0 Mix sets B7965 and BBE84 = min(1,(v/63)^2), pos1 Size sets BBEAC and active tap offsets. Existing size law and 30 taps reused. ID4 enable is explicit B7909. In ordinary foreground 12AA6B..12AA9A, nonzero B7909 calls12790D with D7EB/EE input/output pointers; zero bypasses the core, zeroes send/published ER words, and freezes core state and ramp. This differs from executing the disabled branch of the isolated ER wrapper. Reference retains that distinction; the mailbox abstraction publishes zero when disabled and does not model every scratch/send overwrite (capture refreshes before normal next foreground). Wrapper127927..12795B/127977 scales raw A/B by wet and old ramp, increments .001 when enabled/ramp<1, decrements .01 when disabled/ramp>0 and clamps negative to0. Caller gating means disabled branch not normally invoked.

**Correction to Stage7I routing:** ER send12641D..126432 and RV send1264B8..1264CF add *both* independent Delay returns to each branch, not one return per channel. Exact arithmetic grouping (A+DL_A)+DL_B and (B+DL_A)+DL_B. ER capture uses post-DL-dry B7E06/07, RV capture uses B7E06/07 after ER dry/return mix. Only parity B78E5=0 updates send; RV also sets B78F1. Both kernels consume A; B retained for trace/ABI, not asserted physical stereo input. Updated legacy_rv_port_capture and its test expectation (.875,.625 for earlier .5,.25 + .125,.25 fixture).

ER ISR126434..126462 feeds D7F1/F4 directly to FIR12542A with bases B7CE8/B7D2A and C0000 coefficients. **No HPF/LPF on ER return in this window.** Earlier cost model included them by assumption. D7F1/F4 held between publishes; FIR advances even when disabled until history drains. Dry BBE83 computed126465..126478 and126762..12677D using R14=127,R15=64, unity when disabled, otherwise min(1,((127-v)/64)^2). Mix126478..126497: post-DL-dry*ERdry + ERreturn, each channel separately. Delay wet remains separate, later summed at126536..126558. No extra Delay wet gain change.

B78D8 update126498..1264AA: when B78D7 nonzero, if ramp<1 increment .0001 every frame (may overshoot slightly), otherwise hold. When flag zero hold. Direct reset125567 writes R2=0 in vicinity of125510 mute/preset handler; B78D7 written via M5 at125552 and M6 at125879, not yet full command-state-machine proof. Preserve external ownership. The previously verified final RV sum unchanged.

## Tests

verify_er_port.mjs (historical reference; not retained in dev: `../../sharc-cces/tests/legacy/verify_er_port.mjs`) executed against actual pinned LDR using retained limited VISA interpreter: 32 ER dry/mix and B78D8 states, 12 ER/RV parity/send cases, 10 ER output/ramp states, 2 foreground enable/publish cases, max abs error 0. Synthetic register and memory initialization, wrapper epilogue omitted, ER call replaced by deterministic output only in foreground gating test, unrelated SPDIF FIX conversion abstracted (no SPDIF test). No full ABI/40-bit/ISR execution. Previous ER core full-ring comparisons remain unchanged; Node CLI wrapper supplied, not separately executed here.

```sh
node sharc-cces/tests/legacy/verify_er_port.mjs ../pangaea_cp100fx/src/application/Pangaea_CP100FX_1.ldr
gcc -std=c99 -O2 -Wall -Wextra -Werror -ffp-contract=off -Isharc-cces/source/legacy_modules sharc-cces/tests/test_legacy_time_ports.c -lm -o /tmp/test_legacy_time_ports
/tmp/test_legacy_time_ports
```

legacy_time_ports.h (historical reference; not retained in dev: `../../sharc-cces/source/legacy_modules/legacy_time_ports.h`) adds ER port, shared cross-add capture, B78D8 tick. C regression (historical reference; not retained in dev: `../../sharc-cces/tests/test_legacy_time_ports.c`) extended with ER and corrected RV fixture, **new full C host build and sanitizer run not executed in this session**; historical PASS4496 applies only to old commit. No target execution. Cost estimate 786–1288 C / 133–278 optimized cycles/frame at48k (fast memory assumptions plus external sensitivity in [budget](compute-budget.md)); no measured cycles. Next FL/PH instruction comparison and control adapters, then Chorus and remaining effects.
