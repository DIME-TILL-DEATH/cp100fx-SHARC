# Stage7S — Cabinet/PA ordinary route and FIR software exchange

> Historical MONO firmware research, not a current implementation guide. Old research source paths, scripts, build commands and test results below describe the original investigation only; those files are not retained in dev. Maintained code and runnable tests: [effect-library](../../sharc-cces/effect-library/README.md). Current decisions: [library-decisions.md](library-decisions.md). Numerical estimates are not target measurements.

Pinned MONO LDR 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6. C reference (historical reference; not retained in dev: `../../sharc-cces/source/legacy_modules/legacy_fir_exchange.h`). Prior [hardware descriptor map](fir-ir-reconstruction.md). Original ordinary route B78D2=0 only; accelerator return values supplied, not emulated. No production integration.

## Ordinary PA/Cab

At1261CE reads B7902 PA enable. Disabled skips nonlinear and input latch, returns unchanged stack sample. Enabled multiplies input by Master B7B08, odd static clip previously recovered (threshold .1618, below scale4.294115, above .2+.81*d/(abs(d)+.033), d=abs(master*x)-.11), then Level B7B09 and compensation B7B0B sequentially. Store B7E02 even for Flat. If B78D6=0 select previous amp FIR return B7DF4; if nonzero Flat use current nonlinear result. ID11 positions0/2 existing Master, compensation and Level laws; ID23 bank selector in [Preamp port](preamp-port-reconstruction.md). No extra gain after the returned amp FIR in this window. Presence and alternate routing remain separate.

At126213..126237 ordinary Cabinet: B7903 disabled skips input update and leaves stack sample. Enabled stores incoming sample in B7E03 before B78EF selection: zero leaves dry; nonzero uses previous cabinet return B7DF3. Both PA and Cabinet disabled branches retain input latch, so subsequent unconditional batch staging may consume stale held values (not proof of audible bug; see bug register). Cabinet enabled with dry selection still feeds history. ID3 pos0 squared normalized volume used in FIR output sum, pos1..5 no-op in MONO. ID16 dry selection tracked as explicit wet flag; full command encoding and transition/fades outside this API.

## 24-sample software exchange

Original SW12602E..12608F. Given captured blocks B7B28 cabinet / B7B40 amp and prior FIRA outputs A=E1058, C=E3088, B=E44B8, per sample:
- copy primary ring's evicted sample to auxiliary at identical cursor (length4119);
- overwrite primary with captured cabinet input; advance cursor modulo4119;
- write amp captured input to length1047 ring; advance modulo1047;
- output cabinet B7B70 = ((A+C)*0.5)*B7B0C; amp B7B58 = B.
- save B78D3/B78D4; separate subsequent hardware reset/restart126090..97 not emulated.

C exchange takes return blocks as explicit inputs. This is the original software transaction, **not an implementation of original FIRA**. Hardware IIFIR/CIFIR circular-window alignment, start/complete/reset, output indexing and exact two-half effective delay still require target/simulator impulse experiment. Do not equate 4119 ring eviction to 4096 coefficient offset or assume direct 8192 parity. Separate conventional causal IR oracle provided for future product IR8192, deliberately not labelled original output.

## IR ingress

Boot125E43..125E4B: arithmetic shift right8 of RX word, signed float conversion, multiply exact 33FF8CF1 (1.1899999918796311e-7), store. Low8 ignored. Reference conversion handles sign without implementation-defined signed shift. Not 2^-23. Runtime primary/aux transfer and preset geometry already mapped; full protocol/READY stream state machine not implemented.

## Verification

verify_fir_exchange.mjs (historical reference; not retained in dev: `../../sharc-cces/tests/legacy/verify_fir_exchange.mjs`) executed on pinned blob:
- 8 exchange states incl cursor wraps and varying volume; 74680 comparisons (all three rings + two 24-word output arrays + cursors), max0. Actual restricted loop with synthetic captured blocks/accelerator outputs.
- 96 ordinary route states /288 checks, all PA/Cab enable/Flat/wet combinations x6 signed samples, max0; original high-clip divide delayed slots abstracted with host float32 division, no full ISR.
- 27 PCM24 words (9 signed samples x3 low-byte patterns), max0; ASHIFT -8 modeled locally.
C source and host test added (not compiled in this pass); direct oracle impulse test source covers8192, not original accelerator. Existing rough estimates retained: PA clip tens of cycles plus separate FIR engine; Cab host service approximately10–60 cycles/frame, hardware and contention measured later. No detailed slot recalculation. Next remaining Master/Presence routing, exact RF RNG, alternate routes and chain-level qualification.
