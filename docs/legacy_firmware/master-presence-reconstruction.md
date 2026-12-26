# Master EQ and Presence — Stage 7T

> Historical MONO firmware research, not a current implementation guide. Old research source paths, scripts, build commands and test results below describe the original investigation only; those files are not retained in dev. Maintained code and runnable tests: [effect-library](../../sharc-cces/effect-library/README.md). Current decisions: [library-decisions.md](library-decisions.md). Numerical estimates are not target measurements.

Original MONO ID9 pos7–11, separate from the five parametric bands. Shared verified DF-II kernel (12540D..125423). Header `legacy_master_presence.h` supplies explicit stage calls, not a complete ISR router.

| Stage | Wire | Gain dB | Frequency | Shape |
|---|---|---|---|---|
| Presence | 7 | v * float32(31/127) | 6000 Hz | high shelf S=.3 |
| Master low | 8 | v-24 | 120 Hz | low shelf S=.71 |
| Master mid | 9 | v-24 | programmable | peak Q=.71 |
| Master frequency | 10 | unchanged | high byte then low byte | recalculates mid |
| Master high | 11 | v-24 | 7000 Hz | high shelf S=.71 |

Presence 129651..129663 coefficient destination C0090, mid 129719..12972E C009B, high 129747..129753 C00A0. Low shelf 129671 onward: fixed angular frequency word 3C80ADFD (120 Hz), slope factor 3ED12074 (1/.71-1). Low formula is prior source-assisted reconstruction, not part of new argument-window check. All coefficients use existing mathematical helpers; original helper execution/rounding is unresolved.

Frequency setter 12953D: first byte shifts left 8, stores BD745, sets BD744 pending, does not update active frequency; second OR at129555, unsigned conversion to float BD7CD, invokes 12906A with BD7C5 gain, Q=.71 and C009B then clears pending. Original accepts even nonphysical frequencies. Reference consumes the transaction but rejects completed 0 or >=24000 Hz and leaves valid coefficients intact. Explicit init frequency required; not original startup defaults.

Routing evidence: master three-section call1267EF, states BD7A8, enable flag B7910. Presence one-section calls1267BC (B7E05) and126713 (B7E06), C0090, state pointer BD7A0 from caller. EQ/PA enable tests at1262C1/1262CC and1265FB onward feed these alternate routes. Exact mode-dependent placement and global fade sequencing still need full ISR trace; do not unconditionally apply Presence merely because PA enabled. Reference exposes selected flag rather than inventing routing.

Verifier `node sharc-cces/tests/legacy/verify_master_controls.mjs <MONO LDR>`: 404 states, 1616 comparisons, maximum error zero, using direct JS function execution against pinned LDR 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6. Checks 3 setter argument windows x128 and ten high/low transactions (20 states). Helper call abstracted; not original filter coefficient oracle. Existing DF-II check covers shared core. New C test source added, not compiled here. Rough estimate three-section Master 60–120 / 25–55 cycles, Presence 20–40 / 8–20; no target measurements or detailed budget update. Production unchanged.
