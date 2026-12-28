# Provisional A2 Full product profile — owner decision 2026-12-26

> Historical MONO firmware research, not a current implementation guide. Old research source paths, scripts, build commands and test results below describe the original investigation only; those files are not retained in dev. Maintained code and runnable tests: [effect-library](../../sharc-cces/effect-library/README.md). Current decisions: [library-decisions.md](library-decisions.md). Numerical estimates are not target measurements.

This is a planning requirement, not the original MONO signal order, fixed ABI, production implementation or guarantee of realtime fit. Inspired by Ultima. Fixed Noise Gate, NAM A2 Full, IR player (prior target IR8192/FIRA); one selectable PRE FX and one selectable POST FX around NAM+IR; each selectable CM, RF, CH, FL, PH, EQ, or Off. One spatial slot selects DL+ER together OR one RV mode OR Off. For estimates assume Noise Gate → PRE → NAM → IR → POST → spatial. Owner has not specified exact spatial placement, duplicate FX permission, stereo processing policy or switching/tails semantics. Allow duplicate effects as conservative cost envelope; independent states required if eventually permitted. No Tremolo, Preamp or Power Amp in this preliminary Full selection; still reconstruct all legacy modules, retain for other profiles. No STM32 protocol, production code, preset ABI or LDF change.

## Cost model

Source dev HEAD 0d772f8e36e10186d453fc68922d76080e070ba9 verified; measured near-return A2 Full handler maximum 230444 cycles/32 frames = 7201.375 cycles/frame; includes current platform. Actual DEV_BOARD 400MHz/48828.125Hz =8192 cycles/frame, spare990.625, additional allowed for 10% reserve floor(0.9*262144)-230444=5485 cycles/block (171.40625/frame). Nominal 400MHz/48k budget8333.333, spare1131.958, 10% reserve 298.625/frame. Do not add old platform twice. Base addition Gate8–18 + Cab host service10–40 =18–58 cycles/frame optimized projected. FIRA execution deadline separate. Model mono invocation for both slots; post-stereo per-channel implementations, new dispatcher, RF random refresh, FIR/SDRAM contention, transition/tails, output chain changes are extra. CH uses worst Detune plus four LUT external accesses, FL/PH one possible external LUT access, ring in fast memory; spatial external sensitivity 4–12 cycles/logical access as in prior model. C estimates maintained separately in compute model rows; Full slot scenario uses optimized targets only, not current C readiness. EQ and compressor partial estimates, no complete proof of optimized math. Spatial includes 24k kernels AND 48k return costs. DL+ER conservatively sum both return costs. Potential sharing must prove equivalent. All seven RV modes evaluated individually.

Reproducible model (historical reference; not retained in dev: `../../sharc-cces/tests/legacy/estimate_compute_budget.mjs`) enumerates 441 ordered slot combinations (7×7×9); includes Off. Table examples and worst upper-bound row:

| PRE | POST | Space | Extra cycles/frame | Total cycles/frame | 400MHz/48k | DEV_BOARD |
|---|---|---|---:|---:|---:|---:|
| Off | Off | Off | 18.0–58.0 | 7219.4–7259.4 | 86.6–87.1% | 88.1–88.6% |
| EQ | PH | Off | 111.0–243.0 | 7312.4–7444.4 | 87.7–89.3% | 89.3–90.9% |
| CM | CH | Off | 164.0–406.0 | 7365.4–7607.4 | 88.4–91.3% | 89.9–92.9% |
| EQ | FL | DL+ER | 451.0–1067.0 | 7652.4–8268.4 | 91.8–99.2% | 93.4–100.9% |
| CM | CH | RV Room | 623.5–1549.0 | 7824.9–8750.4 | 93.9–105.0% | 95.5–106.8% |
| CM | CM | RV Room | 627.5–1591.0 | 7828.9–8792.4 | 93.9–105.5% | 95.6–107.3% |
| CM | CM | RV Room | 627.5–1591.0 | 7828.9–8792.4 | 93.9–105.5% | 95.6–107.3% |

Upper-bound worst by this model: CM+CM+RV Room, not a supported combination promise. Out of 441 combinations, 9 meet 90% in this illustrative upper-bound DEV_BOARD model before uncharged work; 33 at nominal 48k. These are not verified availability limits. At actual DEV_BOARD, spatial effects are particularly constrained by half-rate return and SDRAM stalls; optimize/measure those first, preferably DMA prefetch, shared return only if equivalent, and test FIRA concurrently. No promise all choices fit. Maintain user selection intent; if not feasible, qualify combinations and/or optimize further, not silently disable blocks. Cabinet8192 FIRA occupancy/deadline separately in compute-budget. Fixed100 preset slot memory unchanged; don't reduce allowance on assumption of mutually exclusive effects until state/transition lifetime defined.

Next: target Gate + NAM + FIRA first, then each PRE/POST effect in isolation and pairs, then DL+ER or each RV; measure complete worst32-frame callback including IRQ/DMA, transition/tails and stereo routing. Keep 10% reserve goal. Continue legacy reconstruction independent of Full restrictions.
