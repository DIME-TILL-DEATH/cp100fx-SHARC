# Legacy MONO Tremolo — stage 4, parameter/control reconstruction

> Historical MONO firmware research, not a current implementation guide. Old research source paths, scripts, build commands and test results below describe the original investigation only; those files are not retained in dev. Maintained code and runnable tests: [effect-library](../../sharc-cces/effect-library/README.md). Current decisions: [library-decisions.md](library-decisions.md). Numerical estimates are not target measurements.

2026-12-25. Original LDR blob 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6. SW = short-word program address, DM = normal-word data address. Targeted manual VISA decode against [SLEIGH](https://github.com/roblg/ghidra-sharc/blob/main/data/languages/sharc214xx.sinc), all tag3/tag4 records. No original symbols, complete CFG, CCES execution, or original-output golden vectors. MCU anchors: [tremolo_setters.h](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/accessors/tremolo_setters.h), [tremolo_setters.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/accessors/tremolo_setters.cc), [guimodules.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/gui/menus/modulesmenu/guimodules.cc), [system.cc](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/src/application/system.cc). Earlier [LED anchors](led-reconstruction.md).

## 1. Dispatch and state

ID10 -> SW 125B26 -> 12D80E. DM E4BE2..E4BE8 contains 7 parameter case addresses. Setter extracts index from low byte (023e 1010 0024), checks against 7, extracts value by LSHIFT -8 (023e 7800 f814) from upper byte of the 16-bit argument. Indirect table dispatch at 12D827..12D831; instructions preceding the jump supply shared operands (including F8=8 and assembled time), so a case address is not a standalone ABI entry.

| Position | MCU name / preset byte | DM table slot | SW case | DM result |
|---:|---|---|---|---|
| 0 | INTENSITY / 91 | E4BE2 | 12D832 | E4BEE |
| 1 | RATE / 92 | E4BE3 | 12D85C | E4BDC |
| 2 | LFO_MOD / 93 | E4BE4 | 12D891 | E4BE1, E4BF1, E4BF2 |
| 3 | MS / 94 | E4BE5 | 12D8DA | E4BEF |
| 4 | TIME_LO (actually high byte) | E4BE6 | 12D8E6 | E4BF4 |
| 5 | TIME_HI (actually low byte) | E4BE7 | 12D8F5 | E4BF4, E4BDC |
| 6 | LFO_TYPE / 158 | E4BE8 | 12D911 | E4BF0 |

TAP preset byte 129 controls subdivision on MCU; not sent as such. System::setTremoloTime sends high byte first, low byte second; valid positive time <2731 ms. Module enable ID4 position9: 1254BA indexed write with base B7902; B790B = B7902+9. Direct reads 12654E and 12D68E in audio path / Tremolo. Not an additional ID10 case.

## 2. Math helper identification

- SW 124BC1: power candidate powf(base, exponent) via F4/F8. Strong evidence log/exp approximation tables at B205B..B207C: 2^(-n/16), ln(2), ln(2)^2/2 etc., call sites exponent 2 or 8, subsequent normalization. Full helper numerical emulation not done.
- SW 12501D: square-root candidate sqrtf(F4). RSQRTS F0=F4 at 125024 (0922 fa0c 5040), Newton/refinement operations and return. Identification inferred from code, no target verification.
- Relative CALL target 124300/124303 (depending PC convention/start label); division candidate, RECIPS and reciprocal refinement. Critical: calls at 12D847/12D877/12D8AC/12D8FE are delayed. Constant F4 in delay slot is numerator, F8 receives prior result (denominator); do not use the lexical order as post-call multiplication. For normalization earlier result preserved in F15.

## 3. Reconstructed coefficient equations

The equations are algebraic reference for valid GUI values 0..127, not bit-exact. Preserve operation ordering for later comparison. Initial phase step E4BDC=1e-5 (3727C5AC), gains E4BDD..E4BE0=1, shaping E4BE1=0.01.

### Intensity (provisional helper semantics)

12D832 calls sqrt candidate 12501D with F4=FLOAT(value) (delay compute a410), 12D83E calls same with F4=127 (42FE0000), delay compute 1F00 saves F15=R0. 12D847 calls divider with R8=R0 and F4=1.5 in delay slots; 12D84E `0193 02f0` F2=F15*F0, 12D850 writes E4BEE. Candidate equivalent D=1.5*sqrt(value)/sqrt(127). This is an internal depth, not UI output gain or modulation percent. Range 0..1.5.

### Rate (high confidence)

12D85F and 12D86E call pow candidate with exponent F8=2 (40000000), inputs value and 127. 12D877 delayed relative call to division helper: F8=pow(127,2), F4=0.0003 (399D4952). 12D880 `0193 01f0` F1=F15*F0. 12D882 loads 1e-6 (358637BD); 12D885 `0188 1212` F2=F1+F2; 12D887 stores E4BDC.

```c
step = powf(value, 2.f) * (0.0003f / powf(127.f, 2.f)) + 0.000001f;
```

At one update per 48k audio frame, nominal fLFO=0.048+14.4*(value/127)^2 Hz (0.048..14.448). Actual float accumulation and cadence need target comparison.

### TAP (high confidence)

12D8E8 `023e 0000 0821` R2=LSHIFT R1 BY 8; store E4BF4 at 12D8EB. Next low-byte path uses common predispatch addition, stores combined time at 12D8F7. 12D8FA `ca82` F8=FLOAT R2; 4F800000 and conditional addition for unsigned conversion. Delayed divider call 12D8FE with F4=3CAAAAAB (0.02083333395421505f ~=1/48). 12D907 stores F0 into E4BDC. Equivalent step=(1/48)/milliseconds; latest Rate or TAP overwrites same variable. Zero/invalid values uncharacterized; do not silently clamp or claim behavior for invalid input.

### LFO Mod (high-confidence algebra, shaping semantics not fully reconstructed)

12D891 loads F2=127; 12D894 `0188 242e` F4=F2-F14 where F14=FLOAT(value). F8=8 from dispatch; pow call 12D896. 12D8A3 pow(127,8). 12D8AC delayed division with F4=20.0 (41A00000); 12D8B5 F2=F15*F0; 12D8BA adds 0.0005 (3A03126F); store E4BE1 at 12D8BE.

12D8BB loads 3BCE69A0=0.006299212574958801; 12D8C1 multiplies by F14. 12D8C3 loads 0.1, 12D8C6 loads 3C010204=0.007874015718698502. 12D8C9 F2=F14*F2; 12D8CB adds F0+F1, store E4BF1/E4BF2 at 12D8CD/12D8D0.

```c
shaping = powf(127.f-value, 8.f) * (20.f/powf(127.f, 8.f)) + 0.0005f;
normalized = value * 0.007874015718698502f;
threshold = value * 0.006299212574958801f + 0.1f;
```

Ranges: shaping 20.0005..0.0005 (decreasing); normalized 0..1; threshold 0.1..0.9 immediately after setter. E4BF2 is also overwritten by sawtooth processing, not a permanently fixed threshold. No reconstruction of arbitrary invalid modulation values.

## 4. LFO and gain path (partial stage 5/7 head start)

Audio call at 12673B -> 12D5F7. Reads phase E4BE9, step E4BDC at 12D60A/12D60D, add 12D610, compare against 1 at 12D615, phase write at 12D625. Wrap around normalized cycle; exact >= versus > boundary and phase reset semantics remain. LED selector6 controls quadratic PWM as documented previously. 12D65F..12D675 adds 0.5 to phase and conditionally subtracts 1, writes second phase E4BEA. The 180-degree relationship is visible independent of waveform.

| MCU type | Binary branch anchor | Evidence |
|---:|---|---|
| 0 Sin | 12D66D -> 12D7C3 | table DM 69002A, scale 65535 (477FFF00), lookup and arithmetic including division helper at 12D7DE/12D7F9, shaping E4BE1 |
| 1 Square | 12D676/12D67C -> 12D79C | comparisons to E4BF2, assigns 0 or 1 to waveform state |
| 2 Sawtooth | 12D67F/12D682 -> 12D738 | compares normalized E4BF1 to 0.5, power calls with phase/complement and exponent related to modulation; exact branches/exponent handling open |

The 69002A lookup is NOT initialized data in the LDR; falls inside ZERO_LDATA, generated in startup 125D6D..125D7A using previous tables built with calls 124EC3 (125D00/125D30/125D58, constant 38C910A4 near 125CEF). Need reconstruct generator and exact index, normalization and nonlinear sine shaping; do not substitute a generic sin() and call it original. Exact square boundary and saw waveform likewise open.

Wave state E4BEC/E4BED. Common gain region 12D685..12D726:
- 12D694 `4dfe 0e13 0c2b` multiplies depth F2 by waveform A F11 into F12 (with parallel operation). 12D697 `01d9 2c80` multiplies depth F2 by waveform B F4 into F2 and computes F12=F8-F12; F8=1.5. 12D699 `0188 2182` F1=F8-F2. Thus target candidate gA=1.5-depth*wA, gB=1.5-depth*wB.
- 12D6A0/12D6A3 target values E4BDE/E4BDD; E4BEF mono/stereo read at 12D6A6; conditional copy F12 to F1 at 12D6AB for mono candidate. B790B read at 12D68E gates behavior; branch 12D71E writes both smoothed gains 1.0.
- 12D6AD..12D71C uses current E4BE0/E4BDF and compares, adds/subtracts 0.01 (3C23D70A) with branches and zero-related handling. This is separate gain smoothing, not LED PWM; exact overshoot/clamp and enable transitions open. Do not invent a standard one-pole or claim the step always reaches target without overshoot.
- Output path 126693 reads B7E06 and 126696 reads E4BDF; 126699 `0193 0f21` F15=F2*F1. 1266A6 writes B7B0F for output monitoring. 1266BE reads B7E07, 1266C1 reads E4BE0, 1266C4 `0193 0b21` F11=F2*F1. Subsequent ABS/threshold output shaping and later DAC/monitor conversion. This proves actual audio multiplication of both channels and puts it late in observed output region; still need trace producers of B7E06/07 through delay/reverb/ER and conditional CFG before fixing overall chain order. Call location alone is not processing order.

## 5. Isolated C reference and checks

legacy_tremolo_control.h (historical reference; not retained in dev: `../../sharc-cces/source/legacy_modules/legacy_tremolo_control.h`) contains only four coefficient functions (including provisional intensity identification). No executable DSP effect or guessed waveforms. Uses host libm not legacy approximations; preconditions 0..127 and nonzero TAP. Header has no production includes; checked .cproject source entries: root excludes tests; source includes files recursively, so chose header-only rather than an auto-discovered .c. Build configuration unchanged.

Reproduce from repo root:

```sh
cc -std=c99 -O2 -Wall -Wextra -Werror -ffp-contract=off sharc-cces/tests/test_legacy_tremolo_control.c -lm -o /tmp/test_legacy_tremolo_control
/tmp/test_legacy_tremolo_control
```

Host C test executed on identical text in temporary layout; PASS all 128 UI values, 2730 positive TAP times, 6 literal-bit assertions. Max absolute vs independent double equations: rate 4.45663e-11, depth 1.30311e-07, shaping 1.34355e-06, threshold 5.16261e-08, TAP 6.20882e-10. Initial strict-decreasing assertion for shaping failed near float floor because of equal rounded values; corrected test to nonincreasing, no change to formula. This checks our algebra and host reference only, not the original LDR or audio equivalence. Header SHA256 478f454da095071fa58119921408cb47bafbcffc1d2dc01cf48ca837b2bb2cfd; test SHA256 0dc6e41e784dd7e1cdd7befb7c518dca848ceffc3a6b70cd6e071aae6111fb2c. No CCES build/test or hardware run.

## 6. Next

Stage 4 remains in progress: next complete other module parameter tables and formulas starting with Delay/global tempo (initial anchors in command-dispatch), then modulation/enable; use reconstructed state consumers to build actual audio CFG. Tremolo full waveform, gain state transitions, original math helper validation and complete processing order remain open. No production changes.

## Stage 4 milestone B follow-up on placement

[Audio dataflow](audio-dataflow.md) traces B7E06/07 into Delay foreground inputs D7EA/ED before final gain, published returns into Delay/ER/Reverb mix and then E4BDF/E4BE0 multiplication. Strong evidence Tremolo is late/post time-domain effects on ordinary path, contrary to earlier owner hypothesis; not an exhaustive alternate-route or bit-exact proof. No waveform/state implementation added in this milestone.

## Stage7N — complete sample/control reference

This section supersedes earlier partial-waveform and smoothing descriptions. Original routine12D5F7, tested restricted window12D60A..12D80E, ID10 positions0..6. At12654E..12656B ordinary audio caller branches to12673B only if B790B nonzero; otherwise sets E4BDF/E4BE0=1 directly. Call12673B then jumps back to12656C before final gain consumers126693/1266BE. Therefore ordinary bypass freezes LFO and forces unity (calling isolated disabled routine directly would still advance phase). Time-return sum126536..126560 precedes this update; preserves late Tremolo after DL/ER/RV. Other routes, LED and master/limiter external.

Phase p=old+step, resets to0 only when >1 (not modulo remainder). Second phase q=p+.5, subtract1 only when >1. For Sin type0, index trunc(65535*p) and trunc(65535*q) into bipolar table69002A; with table value v and shaping h=E4BE1, wave=.5*(1+(1+h)*v/(h+abs(v))). SW12D7C3..12D80D; denominator addition and abs in delayed division slots. Startup125D6B..125D7A suggests normalized-to-bipolar transform 2*x-1; full sine generator and original math not numerically reconstructed. Synthetic bipolar table entries used in tests. Type1 Square: phase>=E4BF2 yields1 else0 (both boundaries tested). Type2 Sawtooth: m=E4BF1; m<.5 => exponent1-1.5*m, pow(1-p,e), pow(1-q,e); m>=.5 => exponent1-1.5*(m-.5), pow(p,e), pow(q,e). Store exponent into E4BF2. This means switching Sawtooth->Square without rewriting Mod retains exponent as threshold; preserve state, no silent reset. Type0/1 leave E4BF2 unchanged. Original ordinary m0..1, e>.0.

Target A/B=1.5-depth*waveA/B (even depth0 targets1.5, not unity). When called with enabled and MS=0, copy A target to B; nonzero MS keeps stereo targets. Smoothing compares each prior gain to target: below adds.01, above subtracts.01 with clamp only below0, equal holds; not a target-clamped lerp and may overshoot/oscillate. Disabled isolated wrapper still computes separate raw targets, forces gains1; ordinary bypass does not call it. Multiplication on B7E06/07 remains before nonlinear output shaping.

legacy_tremolo.h (historical reference; not retained in dev: `../../sharc-cces/source/legacy_modules/legacy_tremolo.h`) implements init, all valid ID10 positions, full 3 waveform/state update, separate called/ordinary bypass API and output multiply. TAP high then low, low adds to stored time, rejects zero (reference policy, original zero not established). Uses existing control header unchanged and supplied bipolar table. No production include. verify_tremolo.mjs (historical reference; not retained in dev: `../../sharc-cces/tests/legacy/verify_tremolo.mjs`) executed on pinned blob: 144 states (3 forms x12 seeds x2 MS x2 enable), 1296 phase/wave/threshold/target/gain checks, max abs error0; 49–86 interpreted instructions with helper calls/epilogues shortened, not measured cycles. Includes phase boundaries, depth0/1.5, modulation .5 discontinuity, threshold equality, target equality and overshoot. Synthetic table entries, no LED path/prologue/epilogue, original division and pow internals replaced by checked float32 mathematical calls, no full original binary execution or bit-exact library claim. Node CLI supplied; actual JS function executed.

C99 GCC -O2 -Wall -Wextra -Werror -ffp-contract=off and -O1 -g ASan+UBSan both executed PASS99498. 3 original-window fixtures (tolerance1e-7), 128 control values per form and multi-tick sanity, TAP bytes and bypass. Container DNS blocks raw.githubusercontent.com, so exact local copies used: source f0670085f4c60474a85adc10486c0a7ba972055f, test 73f9aac3c2e7be06349ffa8252da822ef4546c60, unchanged dependency a4aa7e6927525613a666b3cfc637fce8042fa19b. Verify Git blobs when publishing. No complete repo/CCES/target build.

```sh
node sharc-cces/tests/legacy/verify_tremolo.mjs ../pangaea_cp100fx/src/application/Pangaea_CP100FX_1.ldr
cc -std=c99 -O2 -Wall -Wextra -Werror -ffp-contract=off -Isharc-cces/source/legacy_modules sharc-cces/tests/test_legacy_tremolo.c -lm -o /tmp/test_legacy_tremolo
/tmp/test_legacy_tremolo
```

[Budget](compute-budget.md): Square30–60/15–30, Sin85–230/22–45, Saw235–670/25–60 C/optimized cycles/frame; optimized LUT strategy still projection, saw approximation requires quality check. Bipolar table adds256KiB to reference allowance. Next Resonance Filter. Later math-preserving .c/.h separation and production qualification remain separate.
