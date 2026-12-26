# Stage 4E — biquad/tone stack, compressor and nonlinear transfer

> Historical MONO firmware research, not a current implementation guide. Old research source paths, scripts, build commands and test results below describe the original investigation only; those files are not retained in dev. Maintained code and runnable tests: [effect-library](../../sharc-cces/effect-library/README.md). Current decisions: [library-decisions.md](library-decisions.md). Numerical estimates are not target measurements.

MONO LDR 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6. Continue from stage 4D [Ultima comparison](ultima-cross-reference.md), pinned U2 d5828215. Independent source-assisted mathematical reference; no original symbol names, no copied U2 source files, no bit-exact claim. Read initialized tag3 and tag4 blocks; targeted VISA decoding using [SLEIGH](https://github.com/roblg/ghidra-sharc/blob/main/data/languages/sharc214xx.sinc). SW instruction and DM normal-word addresses.

## Peaking helper 12906A

Gain exponent reduction sequence 12906F..129090, literal 3CCCCCCD=0.025, 41200000=10, call124BC1; A stored BD7C6. DM BD730 initialized 3909421F=0.00013089970161672682 (2*pi/48000). Multiply frequency at1290A0..A3; calls124EB4 and124EC3 at1290A4/B0 (cos/sin candidates; the second is also used in startup sine-table generation), results BD7C7/8. Delayed divide1290BF with F8=F15+F15 gives alpha=sin(w)/(2Q), BD7C9; divide alpha/A and add1 gives a0 BD7CA. 1290DF..1290F3 computes pow(10,0)/a0 (unity numerator); BD7CB. No U2 EQ-specific Q transform adopted. General peaking law, signed feedback:
```
A=10^(g/40); w=f*2*pi/48000; alpha=sin(w)/(2Q)
a0=1+alpha/A
b0=(1+alpha*A)/a0; b1=-2*cos(w)/a0; b2=(1-alpha*A)/a0
a1_signed=2*cos(w)/a0; a2_signed=-(1-alpha/A)/a0
```
Stores are particularly useful: I5 receives coefficient destination R8 at129072, then 129106 9B72 writes b2 at offset0 (M5=0), 129113 4BBE 813F b1 at offset1 (M6=1, premodify address), 129123 9B08 0102 b0 at offset2, 12913A 9B08 0003 signed a2 at offset3, 12914C 9B08 0004 signed a1 at offset4. Thus **B2,B1,B0,-A2,-A1** in this helper, not CMSIS order. The specialized five-band helper1293DA has same A/alpha/a0 intermediates and signed feedback but final indexed parallel stores need additional verification. Do not assume layout of every other biquad or assembly recurrence solely from helper12906A. Reference uses algebraic direct form; SHARC state layout and extended intermediate precision open.

## Shelf helpers

High shelf128F7F calls power, trig and divider, then sqrt at129003 and12900C. Constants 2*pi, 1/48000 (37AEC33E), 1 and 2, slope argument and A+1/A terms fit U2 high shelf. Last stores129029..129052. Source-assisted standard shelf reference implements normalized equations, not asserted original operation ordering. Low shelf129671: subtract24 from unsigned control, pow(10,g/40), fixed angular frequency3C80ADFD=0.0157079641 rad/sample =120.000006Hz at48k; literal3ED12074=0.4084507227 ~=1/0.71-1. Two sqrt calls, normalized coefficients written C0096..9A. Low shelf 120Hz slope0.71 strongly supported. Exact remaining intermediate signs/order should be checked against target. No shelf packing claim beyond peaking helper. Presence argument6000Hz, slope0.3, gain law in remaining-controls; master high parameters still to audit.

## Preamp six section control arguments

12994D /1299B4 /129A40: shifts wire value right6 (test group), branch on v>=64, low branch v<=63. Compared per-case arguments with pinned U2 filt.h; CP uses unsigned wire byte directly. Addresses, constants and argument operations support these six sections (coefficient memory order, not DSP traversal order).

| DM coefficients | Control | v<=63 | v>=64 |
|---|---|---|---|
| C00A6 | Low peak | 19*v/63-12 dB, 78Hz, Q0.39 | 7+2*(v-63)/64, same f/Q |
| C00AB | High peak1 | -4*v/63,602Hz,Q0.71 | -4-(v-63)/64, 366+236*(127-v)/63 Hz, Q0.71 |
| C00B0 | High peak2 | 8*v/63-2,1920Hz,Q0.3 | 6+2*(v-63)/64, same f/Q |
| C00B5 | High shelf | 16.11*v/63,6000Hz,slope0.3 | 16.11+9.764*(v-63)/64, same f/slope |
| C00BA | Mid peak1 | 0,460Hz,Q0.49 | 6*(v-63)/64, same f/Q |
| C00BF | Mid peak2 | 6*v/63-6,604Hz,Q1.1 | 3*(v-63)/64,800Hz,Q0.44 |

Anchors: Low129958..129972 and12998B..1299A5; Mid1299BF..1299EE and1299FD..129A31; High129A45..129A98 and129AA7..129B13. Gain multipliers and exact unusual constants in previous cross-reference; separate raw Gain/Volume remain BD746/47. Preserve six sections and CP control, not U2 signed-input translation or presumed processing sequence. Nonlinear Preamp stages still not established.

## Compressor: offset, state and makeup

Correction to earlier scan: DC_OFFSET was not an immediate. Tag4 initialized DM B7E0B and B7E0C **both** contain 15F79688 = 1.00000001954e-25f. B7E0D initialized1. At126D84 load epsilon, 126D87 abs sample, 126D89 sum; log helper124B34, multiply 410AF967=8.685889244, subtract threshold B7E24. 126D9B F2=MAX(F2,F14) (F14 cleared at entry), 126D9D add offset. 126D9F load old envelope B7E0C, 126DA2 subtract target; 126DA4 compare old vs target, 126DA5/DA8 load release B7E49/attack B7E48; GE move126DAB selects release. 126DAD/DAF compute target+k*(old-target); 126DB1 subtract epsilon at126DB4, load slope B7E0D then subtract1, multiply. 126DBE..DC9 multiply ln10/20 3DEBC8E3 and call exp124F93; 126DCA load B7E2D output gain, 126DCD multiply, 126DD0 store envelope, 126DD3 multiply saved input. This matches U2 compressor state machine with CP-specific gain and raw integer controls, not a generic ratio/knee design.
```
target=max(20*log10(abs(x)+eps)-threshold,0)+eps
k=(old>=target)?release:attack
env=target+k*(old-target)
y=x*exp((env-eps)*(slope-1)*ln(10)/20)*outlevel
```
126C95..126CD5 makeup update: threshold B7E24, ratio B7E28, divider126CA2 with F4 threshold and F8 ratio, negate in parallel delay slot to preserve -threshold in F15, 126CA8 computes -threshold+threshold/ratio. exp call126CB0, output dB integer B7E41 converted then second exp126CBF, product at126CC6, 126CCA literal3BE56042=0.007, store B7E2D. CP uses 0.007 vs U2 0.01. Reference takes already-converted dB arguments; threshold/volume byte-to-integer boundary not silently substituted with U2 floating input. Original log/exp approximation and extended precision untested.

## Static power amp and output clip

Power Amp high branch126724..12673A (also126812..126827) and low branch1261DB..1261EE (also126595..1265A7). abs/compare threshold0.1618, low scale4.294115; high subtract0.11, abs of difference plus0.033, divide, times0.81 plus0.2, sign restore. Source-assisted magnitude transfer matches U2 with these exact CP literals. No claim entire Amp includes only this clip: master gain, coefficient banks, Presence, dry/IR routing still separate.
```
a=abs(x)
a=a<0.1618?4.294115*a:0.2+0.81*(a-0.11)/(abs(a-0.11)+0.033)
y=copysign(a,x)
```
Output limiter: 126674 F6=0.91838997, 12669D F9=0.9486, 1266A0 compare F9/F2 (abs), GE bypass; 1266A4 F4=F2-F6, 1266A9 abs and divide1266AB with denom abs(d)+0.001, multiply0.98 and sign restore. Similar second-channel sequence1266C1..1266E4. Above threshold y=sign(x)*0.98*d/(abs(d)+0.001), d=abs(x)-0.91838997; below threshold unchanged. Monitor B7B0F receives F15 before limiter, consistent with stage4D. Sign boundary and legacy math rounding not target-tested.

## Host reference and checks

legacy_biquad_dynamics.h (historical reference; not retained in dev: `../../sharc-cces/source/legacy_modules/legacy_biquad_dynamics.h`), test (historical reference; not retained in dev: `../../sharc-cces/tests/test_legacy_biquad_dynamics.c`). Header-only, no production includes, tests excluded by existing CCES setup. Host compilation and execution performed:
```sh
cc -std=c99 -O2 -Wall -Wextra -Werror -ffp-contract=off sharc-cces/tests/test_legacy_biquad_dynamics.c -lm -o /tmp/legacy4e-test
/tmp/legacy4e-test
# PASS: 25640 checks, compressor max abs error 1.02496321e-07
```
Tests: float literals, all128 tone settings (six section response/stability), peaking pack, both shelf endpoint responses/stability, odd clip symmetry and limiter bounds, 20000 compressor attack/release samples vs independent double reference, reset/silence. Exact tested Git blob header fd32c19462b289db86caae55dbcb83b8e6e36fb7 and test 7212526d0b07feebad5f34b36b95ecda4ae1acc4. This verifies reference algebra and behavior, **not** legacy binary execution, original FIR response, full preamp, or CCES timing.

Next: complete ISR IR/FIR and pre/post routing, then FL/PH, ER/RV and Delay graph/state, CP-specific LFO and RF. Keep stage4/5/6/7 open until required evidence, not merely host PASS.

Stage7P: [Gate and Compressor](dynamics-port-reconstruction.md), full valid-wire adapters and existing sample kernels, 720 Gate states/2880 checks and210 CM states/420 checks max0 (CM log/exp abstracted), C host+sanitizers PASS1808 exact new local source copies + used identical helper definitions. Gate detector advances during ordinary bypass, reopening can leave negative gain (preserve, flag for production decision). CM pos4 Release, bypass freezes envelope. Estimates unchanged18–40/8–18 and190–560/75–195 C/optimized. Next RF RNG and EQ/Preamp/PA/Cab, no production changes.

Stage7Q: [DF-II cascade and parametric EQ](eq-port-reconstruction.md), exact original state/packing loop 72 states/648 checks and ordinary post-cut route32/416, max0. ID9 gain/cuts/placement and ID22 signed controls, pre/post only moves 5 bands; cuts remain post, post history advances even bypassed. C host test source not yet compiled. Presence/Master/Preamp share DF-II helper, remaining routing/nonlinear/controls to close. [Potential defects](legacy-bugs.md), owner prioritizes algorithm recovery over detailed budget. No production changes.
