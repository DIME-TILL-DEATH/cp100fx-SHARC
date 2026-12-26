# Stage7L — Chorus normal modes (MONO ID5)

Pinned MONO LDR 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6. Scope four of six user types, not complete Chorus. [C reference](../../sharc-cces/source/legacy_modules/legacy_chorus.h) and test source; no production include. Prior source [remaining controls](remaining-controls.md).

## Type and controls

MCU chorus_setters.cc sends raw0..5 with no remap; GUI labels Chorus, Chorus S, Chorus x3, Chorus x3 S, Detune, MidSide Dub. Original setter1281B9 increments R4 by1 into R1, stores BBEB2. Thus internal1..6. At1281BD compare R1 with dispatch position R2=4; types1..3 write BBEB3 in delayed return slot1281C8; type4 toggles bit2 ->zero, writes BBEB3=3 and calls rate helper1280D7 (which rebuilds Width/Delay). Types5/6 store BBEB2 but take other return path, no BBEB3 write seen. Direct BBEB3 stores only; no direct sample read in scan. Original initial BBEB2=4, BBEB3=3. Preserve normal type-transition behavior, do not silently rebuild every type change. Reference rejects modes4/5 wire (internal5/6) rather than inventing audio.

| Wire | GUI | Internal | Dispatch BBEB4+internal | Audio |
|---:|---|---:|---|---|
|0|Chorus|1|128067|Two complementary triangle reads, duplicate first wet to both slots|
|1|Chorus S|2|127FE1|Two complementary triangle reads, separate wet slots|
|2|Chorus x3|3|128070|Three sine taps, half their sum to both slots|
|3|Chorus x3 S|4|12807E|Three sine taps, half sum with opposite sign on A|
|4|Detune|5|127FE1|Separate127E3D..127EFE algorithm, not implemented|
|5|MidSide Dub|6|12808E|Fixed filter/delay branch127F97..127FDE, not implemented|

Table also contains internal0 ->127FE1, not exposed by normal setter. Width base1023*n^2 times1.5 if internal>2; Rate base .0002*n^2, if internal>2 compensated divide3 (q=p*(1/3); q-=((q*3)-p)*(1/3)). Delay trunc(v*8.062992095947266f) then half/trunc only internal3/4. Rate setter rebuilds Width and Delay from raw BCED9/BCEDA; width/delay setters independent. Mix linear dry=min(1,(127-v)/64), wet=min(1,v/63). HPF helper127CC4 same 20+980*n argument and common first-order recurrence. Normalized power/division paths use standard algebra in reference; explicit post-normalization scaling windows verified for all six internal types, not full library/ABI equivalence. Actual coefficients stored BBEAF, BCEC6/7, BCECA/B, C0064..66.

## Normal audio kernel

ISR126311..12631D calls127CEE with pointers to B7E06 and B7E07. At127D23..127D94 first order HPF on A (previous x duplicated BCECC/CD, y BCECE/CF), phase BBEAE += BBEAF, reset only above1. LED path bypassed in tests. 127DA6 writes filtered A to main ring BBEC2..BC6C1, length2048, cursor BCEC5. For type1/2 127F01..127F94: t=2*min(p,1-p); two linearly interpolated reads at (cursor+delay+width*t) and (cursor+delay+width*(1-t)) modulo2048. First tap becomes B wet; A is duplicated B in type1, second tap in type2. For type3/4 127DBE..127E28 loop3: idx=trunc(65535*p), three table values, each scales width, reads two adjacent samples, sums all three then halves. Type4 negates A only. No feedback coefficient in normal chorus ring. Return wrapper127FE1..128024 scales each wet by wet*old ramp; both dry terms use original B raw (128045..128055), not independent dry A/B. This is preserved; caller before chorus normally supplies matching mono samples but alternative route not exhaustively proved. Called disabled wrapper leaves raw slots unchanged, still writes history and advances phase/cursor/ramp. ramp +=.01 if enabled and <1; subtract .01 when disabled positive, clamp below0. Cursor decrement modulo2048. Actual caller gating and transitions still to integrate.

Startup125CE9..125D6A generates three 65536-word normalized sine tables at66002A,67002A,68002A. Second and third phase index offsets0x5555/0xAAAA with wrap65536; first literal step38C910A4 (2*pi/65535 approximately). Tables total768KiB; original full table generation not numerically executed. Reference accepts three supplied tables; optimization can use one base table and masked phase indices after confirming same bits. Detune also reads second contiguous 2048-word ring BC6C2..BCEC1. No completed semantics/controls for Detune/MidSide, no source for unrelated scratch fields. Raw type5/6 traces obtained with synthetic state; must decode their extra filtering and envelope before claiming implementation.

## Verification

[verify_chorus.mjs](../../sharc-cces/tests/legacy/verify_chorus.mjs) executed against actual pinned LDR. 24 states (4 modes x6 seeds, phase boundaries, zero width, cursor0/2047, enabled/disabled, varying ramp), full 2048 ring comparisons each = 49152, output, HPF history, phase/ramp/cursor; max abs error 0; 127–169 interpreted instructions, not cycles. Synthetic caller state/pointers; no LED/PWM, prologue/epilogue, original sine library. Added general unsigned FEXT length and observed unconditional non-DB indirect JUMP in limited VISA interpreter. 108 comparisons of type-dependent controls (6 types x6 values x3 branches), max rate error 0. Width starts after base scale, Rate supplies normalized square/base multiplier, MANT AV clear assumed for valid finite nonnegative inputs; Delay exact float-to-int window. No complete setter or libm emulation. Node wrapper supplied; actual JS function executed, not separate CLI. [C test](../../sharc-cces/tests/test_legacy_chorus.c) source includes all normal modes, control limits and short impulse runs; new C build/sanitizers not run in this session. No target cycles.

```sh
node sharc-cces/tests/legacy/verify_chorus.mjs ../pangaea_cp100fx/src/application/Pangaea_CP100FX_1.ldr
gcc -std=c99 -O2 -Wall -Wextra -Werror -ffp-contract=off -Isharc-cces/source/legacy_modules sharc-cces/tests/test_legacy_chorus.c -lm -o /tmp/test_legacy_chorus
/tmp/test_legacy_chorus
```

[Compute budget](compute-budget.md): estimated normal 2-tap70–125 C /28–65 optimized, x3 95–165 C/40–85 optimized cycles per 48k frame. No estimate for unknown full Detune or MidSide. Memory allowance conservatively adds two tables and both 2048-word rings, even though only first ring implemented. Next finish Detune/MidSide, then Tremolo/RF. Owner approved later reorganization into actual module .c/.h and shared DSP utilities; do not combine reorganization with math changes. Production, NAM, STM32 unchanged.
