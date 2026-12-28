# Stage7O — Resonance Filter (MONO ID30)

> Historical MONO firmware research, not a current implementation guide. Old research source paths, scripts, build commands and test results below describe the original investigation only; those files are not retained in dev. Maintained code and runnable tests: [effect-library](../../sharc-cces/effect-library/README.md). Current decisions: [library-decisions.md](library-decisions.md). Numerical estimates are not target measurements.

Pinned LDR blob 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6. Original helper129B22, caller126153 enable B790F branches to1268DA/1268DC call, early before Gate/Compressor and EQ/pre/post processing. No production integration. C core and control API (historical reference; not retained in dev: `../../sharc-cces/source/legacy_modules/legacy_resonance_filter.h`). All filters and modulation timing recovered; exact library random sequence remains open.

## Control corrections and wire API

ID30 positions0..14 as [parameter map](remaining-controls.md). Lo frequency pos4 uses literal3A83126F=.001 (NOT .0005), plus v*3925214D=.02*v/127; corrected legacy_rf_lpf_control and existing algebraic test expectation. High coefficient .02+.24*n, resonance .1+.8*n, threshold .1+8*n, volume .5+2*n, ext .5*n. Attack=exp(-1/(48000*(.0001+.05*n))), Release=exp(-1/(48000*(.01+n))). Rate and TAP shared step law; high/low bytes13/14. MCU GUI lists LPF/HPF/BPF, LFO/Dyn/Ext and Tri/Rand/Rand/2/Rand/3/Rand/4/Rand/6/Rand/8. All15 positions accepted for valid enums and controls. Zero TAP rejected as reference policy. Algebraic conversion uses host libm and normalized multiplication; no full setter math/ABI claim.

## Modulation

129B33..129B50 selects mode BD74B. Mode0 LFO advances phase BD7E3 by BD748, reset0 only above1. Tri type0 uses min(p,1-p), range0..0.5. Mode1 Dyn uses SIGNED input x, not abs; BD7CE envelope = old*a+x*(1-a), a=release if old>=x, else attack. Multiply by BD7E0, cap above at .5 only, no lower clamp. Negative envelope can produce negative mod; later squared. Preserve even unusual behavior. Mode2 Ext directly uses BD7CF. Dyn/Ext do not advance LFO. No claim stability for extreme inputs or invalid states; do not silently insert limiter.

Random types1..6: type1 refreshes when updated phase equals0, no BD7E4 reset. Types2..6 compare old BD7E4 > {1/2,1/3,1/4,1/6,1/8}; if true reset BD7E4=0 before adding step. All random types update BD7E4+=step each call. Call124D73 with prior BD7E5 seed, then124D43; store result as new seed BD7E5, signed FLOAT(result)*2^-32 -> target BD7E8. BD7E7 held approaches target by .001 each frame, subtract branch clamps below0 only, equality holds. Reference needs explicit legacy_rf_random_fn; if refresh required and missing, returns failure before mutation. No generic RNG silently substituted. Static helper anchors:124D73 writes seed to B2081, zero B2080;124D43 uses 4C957F2D/5851F42D multiplier halves and F767814F/14057B7E increment halves (64-bit LCG-like). Exact high-word extraction/return packing at124D59..124D6C not yet resolved, so don't assert standard rand or exact sequence. This is the remaining RF algorithm dependency. Random tests inject deterministic word and check call/seed/target/timing; no actual original RNG execution.

## Four-stage kernel

129B50..129C16. In following algebra each op is float32 in our model; retain f and rounded separately:

```c
f = (mod*mod)*(4*hi) + lo;
r = 1-f; rounded = 1-r;
q = ((5.6*r)*r + rounded)*(.5*r);
feedback = resonance*(1+q);
g = (.8*rounded)*r + f;
pole = 2*g-1;
v = x - old_y4*feedback;
y1 = g*(v+previous_v) - pole*old_y1;
y2 = g*(old_y1+y1) - pole*old_y2;
y3 = g*(old_y2+y2) - pole*old_y3;
y4 = g*(old_y3+y3) - pole*old_y4;
y4 = y4 - y4*(y4*y4)*0.16666699945926666f;
wet = filter==0 ? y4 : filter==1 ? v-y4 : 3*(y3-y4);
out = volume*(wet*wet_gain - .5*(x*dry_gain));
```

Previous v and y1..y4 stored BD7D2..6; BD7D0/1 duplicate old y3/y2 for scratch trace, BD7D9/DA/DB feedback/g/pole diagnostic; C only retains persistent used state. Cubic literal3E2AAAC1. Output dry **negative** half scale, not normal crossfade; preserve actual 129C00..129C16. Called once per ordinary mono frame when RF enabled; otherwise no state advance. Original return R0 float. Coefficients depend on modulation every sample and cubic feedback is nonlinear; prefer core over stationary IIRA for this effect.

## Verification

verify_rf.mjs (historical reference; not retained in dev: `../../sharc-cces/tests/legacy/verify_rf.mjs`) executed restricted original instructions129B33..129DD1. 216 states: 3 filter modes x (7 LFO types + Dyn + Ext) x8 fixtures; 3672 state/return/seed checks (17/state), 69 checked random refresh calls, max absolute error5.960464477539063e-8. 85–138 interpreted instructions with helper calls/epilogues shortened, not measured cycles. Signed inputs, envelope attack/release, phase boundaries, random trigger/nontrigger and stored outputs/coefficients. BTGL and computed jump with compare modeled locally, seed/RNG call bodies replaced by checked synthetic callback word; no full original binary/stack/40-bit or random-sequence parity.

C99 GCC -O2 -Wall -Wextra -Werror -ffp-contract=off and -O1 -g ASan+UBSan both executed PASS1523, nine original-window output/state fixtures, all random trigger variants with explicit provider and no-provider failure, all128 valid scalar controls, bypass and TAP. Source/test blob hashes 73b9a7989781b0ab0c7c0d20f682a91f3e101c71 / 7ac4aa3e7c406f54e751e46fee5233342a16a8db; container DNS blocks direct repo fetch, so exact local copies and only matching used helper definitions from corrected legacy_remaining_controls.h. Full existing test_legacy_remaining_controls.c expectation updated but its entire suite not rerun here. No full repo/CCES/target build. Node CLI supplied, actual JS verifier executed.

```sh
node sharc-cces/tests/legacy/verify_rf.mjs ../pangaea_cp100fx/src/application/Pangaea_CP100FX_1.ldr
cc -std=c99 -O2 -Wall -Wextra -Werror -ffp-contract=off -Isharc-cces/source/legacy_modules sharc-cces/tests/test_legacy_rf.c -lm -o /tmp/test_legacy_rf
/tmp/test_legacy_rf
```

[Budget](compute-budget.md): estimated100–180 C /45–100 optimized cycles/frame at48k, random refresh extra; no large ring or LUT. Next finish exact RNG, then full dynamics/amp/tone/IR processing and chain-level verification. Modular .c/.h refactor later per owner; no production/NAM/STM32 changes.

## Stage7U — exact integer RNG reconstruction

SW124D73..124D7D seed window: B2081 low word receives seed-1 modulo 2^32, B2080 high word zero. SW124D4B..124D6C rand arithmetic implements unsigned 64-bit LCG modulo 2^64, multiplier 0x5851F42D4C957F2D, increment 0x14057B7EF767814F. Return high word masked 0x7FFFFFFF. UUF high product is unshifted per [ADI SHARC Programming Reference p.3-14](https://www.analog.com/media/en/dsp-documentation/processor-manuals/adsp-2136x_2137x_214xx_pgr_rev2.4.pdf#page=88) (signed/signed fractional is the special left shift). Carry from low-word add feeds high-word addition. RF reseeds with the previous returned value on every refresh; generic continuous rand stream differs. New legacy_rf_original_random and legacy_rf_process_original preserve this behavior; callback remains available for controlled fixtures.

Verifier verify_legacy_rng.mjs, pinned MONO LDR: 360 transitions including 180 RF-style reseeded transitions, 189 seed windows, 1458 comparisons, exact words/returns. Direct JS function executed; local opcode-checked overrides model unsupported instructions and skip unused stack restore/prologue/return, no RF full-ISR test. BigInt 64-bit oracle separate from split-word arithmetic. C fixture test added, not compiled here. No hardware measurements. RNG refresh cost only rough tens of cycles depending on 64-bit lowering; no new detailed budget. Prior callback-only RNG limitation superseded at arithmetic level.
