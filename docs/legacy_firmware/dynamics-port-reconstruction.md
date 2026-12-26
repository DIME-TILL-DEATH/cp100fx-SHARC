# Stage7P — Noise Gate and Compressor wire/sample ports

> Historical MONO firmware research, not a current implementation guide. Old research source paths, scripts, build commands and test results below describe the original investigation only; those files are not retained in dev. Maintained code and runnable tests: [effect-library](../../sharc-cces/effect-library/README.md). Current decisions: [library-decisions.md](library-decisions.md). Numerical estimates are not target measurements.

Pinned MONO LDR 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6. C adapters (historical reference; not retained in dev: `../../sharc-cces/source/legacy_modules/legacy_dynamics_ports.h`) reuse existing kernels in legacy_filter_dynamics.h and legacy_biquad_dynamics.h (no duplicate algorithms). Prior [coefficient and dynamics evidence](biquad-dynamics-reconstruction.md), [controls](remaining-controls.md). Product priority from owner [Full slots](full-slot-profile.md). No production inclusion.

## Noise Gate ID28

SW126E83..126F3E, DM B7E4A detector, B7E4B threshold, B7E4C gain, B7E4D attack increment, B7E4F decay increment, B7E51 state. Startup126E44/47 zero detector/gain,126E5B writes state from M6 (1),126E61 sample rate48000. 126F3F dispatcher, three positions: threshold integer trunc(-(17+(127-v)*literal3F0D1A34)), threshold gain exp(db*literal3DEBC8E3); Attack10*v+1 ms, Decay10*v+10 ms, increments1000/(48000*time). Host sqrt/exp/div are algebraic substitutes, not exact legacy math. Ordinary caller12615D calls gate detector unconditionally after RF decision, even if gate disabled. 126164 checks compressor B790E; 12616F checks gate enable B790D, multiply selected signal by stored gate gain or unity (gate detector/gain application are separate). Therefore keep state update on bypass in legacy reference, not a proposed new requirement for all slots. Combined wrapper applies to same sample only; original routing may apply to compressor output. A2 Full product topology is separate.

Detector is unusual: if abs(x)>old_detector store abs(x), otherwise store0 (including equality). State1 closed: detector>=threshold switches to2 without increasing gain. State2 opening: gain+=attack; clamp at1 and switch3. State3 open: if detector<threshold switch4 without immediate decrement. State4 closing: gain-=decay FIRST; if detector>=threshold switch2 even if gain negative; else if gain<=0 clamp0 and switch1. Unrecognized state0 holds gain/state, updates detector (initialization normally state1). Negative gain when reopening is observed legacy behavior, not a proposed desirable product feature. Preserve in research; future production clamp decision requires owner approval and separate test. E.g. gain=.005 decay=.02 detector0 x=.3 threshold=.15 -> gain=-.015 mode2; x=.1 -> gain0 mode1. Not a statement about normal occurrence frequency. No additional limiter inserted.

## Compressor ID29

SW126D79..126DDC; B7E0B and B7E0C epsilon1e-25; state update target=max(log(abs(x)+eps)*8.685889244-threshold,0)+eps; k=release if old>=target else attack; env=target+k*(old-target); gain=exp((env-eps)*(slope-1)*ln10/20)*output_gain; y=x*gain. Caller126164..12616E and1268CD conditional, disabled bypass freezes compressor envelope. Gate application later in legacy caller. ID29 wire positions0 threshold integer trunc(-24-36*sqrt(v/127)), 1 slope=(127-v)/127 and makeup ratio7+120*v/127, 2 output integer trunc(v*literal3E214285), 3 attack coeff, 4 release coeff (MCU still names Knee, handler cm_rl). Attack/release and makeup equations unchanged from earlier work. All helper cases recompute makeup (126D2A/D48 return to126C9B), including attack/release. Adapter takes explicit initial wire preset; during initialization it delays makeup until nonzero ratio to avoid division by zero. This is safe reference init, not original cold-start call-sequence parity. Input and output valid float; do not silently modernize legacy knee/ratio or makeup0.007.

## Verification

verify_gate.mjs (historical reference; not retained in dev: `../../sharc-cces/tests/legacy/verify_gate.mjs`) now covers both dynamics windows. Executed against original pinned LDR:
- Gate: 720 states =5 modes x3 detector values x6 signed samples x8 gains, 2880 comparisons of detector/state/gain/return, max0, 14 negative gain cases, 20–34 interpreted instructions. Checked BTGL and return delay slots locally, no full stack/ABI/ISR emulation.
- CM: 210 states (7 input magnitudes/signs x5 previous envelopes x2 thresholds x3 slopes), 420 envelope and output comparisons, max0, 33 interpreted instructions excluding actual log/exp bodies. Calls checked by opcode and supplied rounded math return; original approximation and 40-bit math unresolved.
- C test new test_legacy_dynamics_ports.c (historical reference; not retained in dev: `../../sharc-cces/tests/test_legacy_dynamics_ports.c`): GCC C99 -O2 -Wall -Wextra -Werror -ffp-contract=off, plus -O1 -g ASan/UBSan, both executed PASS1808. All128 control values, 3 gate fixtures incl bypass, negative and clamp branches, one original CM output/envelope fixture, CM bypass/epsilon. Exact new header/test Git blobs 8872a62cbc2fb1ce116b38702d97ef918a6384cd / 4a37ea65b05dba28f32fbb363e701182d788026d; local copies used with identical relevant definitions from the two existing dependencies (not full repository build). Full setter/initialization and library helper execution not compared. No CCES/board timing or target build.

```sh
node sharc-cces/tests/legacy/verify_gate.mjs ../pangaea_cp100fx/src/application/Pangaea_CP100FX_1.ldr
cc -std=c99 -O2 -Wall -Wextra -Werror -ffp-contract=off -Isharc-cces/source/legacy_modules sharc-cces/tests/test_legacy_dynamics_ports.c -lm -o /tmp/test_legacy_dynamics_ports
/tmp/test_legacy_dynamics_ports
```

[Compute](compute-budget.md): Gate18–40/8–18 C/optimized cycles/frame; CM190–560/75–195. Full slot model unchanged numeric estimates, updated evidence labels. No new large buffer. Remaining exact RF random sequence, compressor libm and control-helper parity, Preamp/PA/EQ/Cab runtime. All legacy modules remain in scope regardless of Full slot restrictions.

Owner decision: Gate non-monotone detector and negative retrigger gain are separately tracked as LEG-002/003 in [potential defects](legacy-bugs.md). No algorithm change.
