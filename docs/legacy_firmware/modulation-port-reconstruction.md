# Stage7K — Flanger and Phaser sample-window comparison and wire ports

> Historical MONO firmware research, not a current implementation guide. Old research source paths, scripts, build commands and test results below describe the original investigation only; those files are not retained in dev. Maintained code and runnable tests: [effect-library](../../sharc-cces/effect-library/README.md). Current decisions: [library-decisions.md](library-decisions.md). Numerical estimates are not target measurements.

Pinned original MONO LDR 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6. Continues [earlier core reconstruction](modulation-er-reconstruction.md) and [control laws](remaining-controls.md). No production source included.

## Original sample comparisons

verify_modulation_ports.mjs (historical reference; not retained in dev: `../../sharc-cces/tests/legacy/verify_modulation_ports.mjs`) executes retained limited VISA interpreter with narrow opcode overrides (FEXT length11, FL indicator BTGL, sine helper table read, stack epilogues). 6 front-end states: FL128251..1282C1 and PH129FF8..12A069, explicit synthetic HPF coefficients and histories; R11/F15 raw source, HPF result F8 FL / F1 PH, duplicated previous input/output words, phase advance and reset only above1. Indicator selector0 deliberately avoids PWM path. No LED test.

FL 8 states SW1282C1..1283BD: both Triangle/Sine, ring boundary0/2047, varied phase/ramp, enabled and disabled wrapper, interpolated output and feedback, cursor decrement, full 2048-word ring compared per state. For sine only call1283AD ->128225 replaced with exact table lookup using checked index and synthetic normalized LUT entry; original startup sin approximation not tested. PH 8 states SW12A069..12A155: phase fold, clamped coefficient, first fixed +3..7 loop all-pass sections, feedback, active and inactive state cells, dry/wet and ramp. Explicit filtered input F1 (not F2, which is overwritten by phase). Both wrappers read/write synthetic input pointer; no stack/RTS or complete caller ABI. Values match mathematical float32 model (max 0), 16384 ring comparisons. Preserve enabled ramp overshoot e.g .999+.01, disabled called wrapper returns dry while core state advances. Original ISR may skip disabled calls; do not treat isolated wrapper as full bypass policy. No 40-bit arithmetic or complete preset state proof.

## Wire adapters

legacy_modulation_ports.h (historical reference; not retained in dev: `../../sharc-cces/source/legacy_modules/legacy_modulation_ports.h`) connects existing independently authored cores and control-law helpers, all eight positions of ID13/ID6. FL type0/1 only, delay trunc(v*8.062992095947266f) from bounded setter trace (not new full setter execution), HPF argument20+980*n, rate .0002*n^2 and width1023*n^2. PH .0001*n^2, center .99*(1-n)^.1, width n, feedback .9*sqrt(n), stages4+v (v0..4, not GUI displayed 4+2*v). Common piecewise linear mix. Control math helpers are algebraic substitutes, not tested original libm. Both raw pre/post and explicit enable retained; valid argument validation is reference API policy. Caller initializes state/coefficients, chooses invocation based on real route, supplies shared FL sine LUT; no LED/TAP or production dispatch. No fresh full C host/sanitizer run in this session; added test source (historical reference; not retained in dev: `../../sharc-cces/tests/test_legacy_modulation_ports.c`) for later regression.

```sh
node sharc-cces/tests/legacy/verify_modulation_ports.mjs ../pangaea_cp100fx/src/application/Pangaea_CP100FX_1.ldr
gcc -std=c99 -O2 -Wall -Wextra -Werror -ffp-contract=off -Isharc-cces/source/legacy_modules sharc-cces/tests/test_legacy_modulation_ports.c -lm -o /tmp/test_legacy_modulation_ports
/tmp/test_legacy_modulation_ports
```

Actual JS verifier function executed on pinned binary; CLI wrapper not independently run. [Compute budget](compute-budget.md): mono FL45–90 C/20–45 optimized, PH8 99–177 C/44–88 optimized, estimates only. No CCES build/board or production integration. Next Chorus, then Tremolo/RF and remaining processing. Keep 100-slot SDRAM and FIR/IIR plan unchanged.
