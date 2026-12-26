# Stage7R — Preamp and Power Amp coefficient bank selection

> Historical MONO firmware research, not a current implementation guide. Old research source paths, scripts, build commands and test results below describe the original investigation only; those files are not retained in dev. Maintained code and runnable tests: [effect-library](../../sharc-cces/effect-library/README.md). Current decisions: [library-decisions.md](library-decisions.md). Numerical estimates are not target measurements.

Pinned MONO LDR 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6. C reference (historical reference; not retained in dev: `../../sharc-cces/source/legacy_modules/legacy_preamp_port.h`). No production inclusion or original coefficient bank data republishing.

## Preamp (ID26)

B790C enabled branch1261BB ->126829. Read Gain BD746, coefficients C00A6, history BD7B8; load early stack signal, multiply Gain into F4 before call12683C ->1253F6 with count6. Shared [DF-II cascade](eq-port-reconstruction.md) runs in ascending coefficient-memory order. On return F0, clip SW126843..12689E, multiply Volume BD747 and publish monitor B7DF5 in delay slot126876, return early mono signal before PA/cab. Disabled branch skips this path (no state advance). Gain 1+5*v/127, Volume v/127, reserved pos2 no store; Low3 changes section0, Mid4 sections4/5, High5 sections1/2/3 using previously recovered [tone arguments](biquad-dynamics-reconstruction.md#preamp-six-section-control-arguments). High shelf section3. C initializes from explicit controls, not assumed original preset. Coefficient math uses existing algebraic host helpers; exact original library/rounding remains open.

The nonlinear function is **asymmetric**, not the Power Amp static clip:
- x >= float32(0x3E5E2D62) = .2169699967: d=x-.12; y=.54*d/(abs(d)+.03)-.1954409927.
- x <= -float32(0x3F3631F9) = -.7117000222: d=-x-.53; y=-(.8*d/(abs(d)+.1)+.1956900060).
- Otherwise y=x.
- Multiply by Volume after clip. Exact float literals taken from 12684C..126870 and12687A..12689E; asymmetry is observed not a proposed defect by itself. Threshold equality goes through nonlinear branch. No invented oversampling or symmetric clamp.

verify_preamp.mjs (historical reference; not retained in dev: `../../sharc-cces/tests/legacy/verify_preamp.mjs`): executed 84 original nonlinear states /168 comparisons (return and monitor), max0, 12–22 interpreted instructions excluding divide helper and stack epilogue. 21 input values including adjacent float32 at both thresholds x4 volume values; exact checked divide delay-slot inputs, host rounded divide used instead of original library. Six-section recurrence separately verified at Stage7Q. Full original setter and combined caller ABI not executed. C test source added, not compiled here.

## Power Amp ID23 bank selector

[Prior mapping](amp-type-tables.md) 23 entries at E0029. Executed all 22 copy windows (1024 words each) and Flat flag window. 20 ordinary copy loops exact raw uint32; types2/3 scale **all 1024 words** by1.5 (including first/last), confirmed with original loop and final multiply/store at127A6F..72 /127A8B..8E. Flat type8 writes B78D6=1, leaves active E44D0 bank unchanged. Normal type path clears flag before dispatch (127A27). 23 cases /23552 coefficient comparisons including 1024 unchanged Flat words, zero mismatches; no full dispatcher/prologue/accelerator execution. Reference bank loader accepts caller-provided 22 banks, no duplicated coefficient dump. Actual PA processing including clipping, Flat/direct selection, presence, cabinet route and FIRA latency remains partially open; do not claim finished PA from copy test.

Rough estimate Preamp6 DF-II + Gain/Volume + one conditional divide ~135–300 C /55–120 optimized cycles/frame; no target timing, no slot recalculation. Bank load is a parameter update, not steady audio cost. Next Master/Presence routing, Cabinet batch/PA path and exact RF RNG. Production, NAM, STM32 unchanged.
