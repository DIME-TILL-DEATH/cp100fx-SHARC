# Legacy DSP compute budget — planning baseline (2026-12-26)

Owner decision: every reconstructed processing module must have a compute-cost entry for the current C reference and an optimized SHARC implementation target. Keep this table current as reconstruction proceeds; measure actual target cycles when feasible. Scope MONO signal route and full-rate logical audio **frame** (one sample per channel), not cycles per individual scalar in an interleaved stereo array. No changes to production, NAM or clock setup in this milestone.

## Status and units

- **M** = measured core cycles in named CCES simulator or hardware configuration, with block size, memory placement, IRQ state, min/avg/max. Hardware and simulator are different measurement classes.
- **E** = planning estimate from current C source structure and explicit instruction-cost assumptions; not compiled CCES assembly or a measured performance range.
- **P** = projected cost for an incomplete module, or an optimization that has not been implemented. Never count P as verified capacity.
- A source-level operation count, FIR tap count, and restricted VISA interpreter instruction count are NOT measured cycles. Host wall time is not convertible to SHARC cycles.
- Normalize steady-state cost to full 48 kHz frames. For DL/ER/RV: C_frame = C_core24/2 + C_return48 + C_routing48. The return is stereo wet even though each core consumes mono. At block32 there are 16 half-rate ticks if scheduled once every two frames; measure peak/bursty execution separately.

Budget = CCLK/Fs; percent = 100*C_frame/(CCLK/Fs). Cycles per 32-frame block = 32*C_frame.

| Clock/Fs | Available cycles/frame | Available cycles/32 frames | Current measured Full handler peak % | Raw spare cycles/frame | Spare to 10% reserve cycles/frame (before untimed dispatcher) |
|---|---:|---:|---:|---:|---:|
| 400 MHz / 48000 Hz | 8333.333 | 266666.667 | 86.416 | 1131.958 | 298.625 |
| 450 MHz / 48000 Hz | 9375.000 | 300000.000 | 76.815 | 2173.625 | 1236.125 |
| 400 MHz / 48828.125 Hz | 8192.000 | 262144.000 | 87.907 | 990.625 | 171.406 |
| 450 MHz / 48828.125 Hz | 9216.000 | 294912.000 | 78.140 | 2014.625 | 1093.000 |

DEV_BOARD configured Fs=25 MHz/512=48828.125 Hz; MONO/STEREO nominal48 kHz ([config](../../sharc-cces/source/cp100fx_config.h)). Fitted DEV_BOARD D2 -4B 400 MHz grade, 400 MHz inferred in prior board SDRAM report; [memory report](../nam/production-memory.md). 450 MHz only for a suitable speed grade, PLL, voltage and board timing; do not overclock -4B. Legacy LDR 442.368 MHz estimate is not a new-board clock recommendation. No clock changes.

## NAM baselines

A2 Full **M (current hardware handler)**: [dev pinned 0d772f8 audio ISR report](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/blob/0d772f8e36e10186d453fc68922d76080e070ba9/docs/nam/audio-isr.md). Folded-only, one mono trained amp_cab capture, Release, DEV_BOARD 400MHz /48828.125Hz, internal SRAM, 32 frames. Conservative observed near-return peak across both runs230444 cycles/block =7201.375 cycles/frame; long warm restart1125746 blocks, max230414, zero observed deadline/DMA/MODE1/clip counters. First run had a single DMA/entry anomaly, not reproduced. Existing audio unpack/pack, DMA observation and publisher included, vector/dispatcher/prologue/epilogue/final publication not fully measured. Not WCET or arbitrary-model proof. Raw spare31700 cycles/block; at 10% reserve allow ≤5485 additional measured cycles/block (171.40625/frame) less untimed overhead. At nominal48k, projection raw spare1131.958/frame, 10% spare298.625/frame. Do not double-count existing platform cost in combined scenarios. The baked model already includes cabinet; separate IR intended for amp-only captures.

Historical A2 Full **M (isolated Cycle Accurate Simulator)**: CCES2.12.1 Release ADSP-21489, 40 blocks, IRQ masked, synthetic model, wrapper included. Avg 263084 cycles/32 = 8221.375; max 263099/32 = 8221.84375. See [verified Full result](../nam/a2-full-sharc-plan.md). The historic scalar Full 52933 cycles/frame is a separate retired-performance baseline, not a real-time option. 7000 is an existing optimization **goal**, not an attained result. Current clock table uses the newer hardware handler peak, projecting unchanged cycle count across clock/Fs variants only; contention and actual board behavior may change it. 7000 remains a separate optimization goal, not an attained handler result.

A2 Lite **P**: [shape and scalar implementation](../nam/a2-lite-math-mapping.md), [scalar source](../../sharc-cces/source/nam/nam_a2_scalar.c). No Lite CCES or hardware cycle result found in retained docs. 23 layers, sum kernels156, 3 channels: 1404 conv products +198 residual products (22 active residuals) +69 mixin +48 head +3 rechannel +1 scale =1723 weighted multiplications/frame. Full: 11713 by same count. Bias, activations, head accumulation, ring management and loop overhead additional. Weights1871 versus12146 include unused final residual stream weights, biases and scale; not a direct cycle count. 1723/11713 =14.71%. Full scalar 52933 times ratio is ~7787, but loops fixed per layer and three-channel packing differ. **8k–14k cycles/frame** is an explicit scalar planning bracket, not measured nor a bound. Optimized Lite bracket **1800–3500** cycles/frame assumes approximately 0.8–1.5 cycles per weighted multiply with accumulation/address work plus 18–40 cycles/layer fixed overhead (rounded; activation/head work must be confirmed). Three channels cannot use existing even-channel Full kernel unchanged. Test scalar unrolled 3x3, paired outputs plus scalar third, and frame-parallel schedule; verify against Core. These are engineering scenarios only; actual results may fall outside.

## Cost model and current module rows

Reproduce the numeric model: `node sharc-cces/tests/legacy/estimate_compute_budget.mjs` (function executed in JS analysis runtime; Node wrapper supplied for local use). Ranges below are assumptions, not statistical intervals or worst-case guarantees; no CCES compiler output for these C references is available here.

C reference assumes Release inlining, no debug instrumentation, coefficients precomputed except existing per-sample expressions, no additional SDRAM stall, FIR/filter state and coefficients in fast internal memory. Basic scalar float or integer op ~1 issue cycle, load/store/address and loop/branch additional. FIR C tap 5–8 cycles (two loads, multiply/add, index and loop; possible overlap). First order 10–20, biquad18–32 cycles per scalar channel. For expensive variable remainder or scalar div assume20–80 cycles per expression; actual helper may be outside this range. Common RV constant modulo strength reduction assumed; if CCES calls a library per modulo, replace cost after disassembly. Runtime integer-to-float coefficient normalization (ER weights, RV weights/127) assumes constant-divisor lowering; if it emits a software helper, add measured helper cost times actual call count (e.g. 30 dynamic divisions per ER core tick, 21/30/38 active RV output weights plus other variable K). These assumptions are deliberately explicit; don't treat current C upper estimate as safe scheduling bound.

Optimized target assumes SHARC DAG circular addressing or proven single-wrap/remainder reduction, hoisted normalized weights, paired A/B state and SIMD where independent, parallel PM/DM loads, multifunction arithmetic, unrolled small loops and no allocation. For stereo64-tap return model 64 paired tap issues at1–2 cycles each +2 paired first-order stages at6–12 +12–32 overhead = **88–184 cycles/frame**, versus C 128 scalar taps*5–8 +4 first order*10–20 +12–24 = **692–1128**. Pairing is conditional on layout and instruction schedule; if scalar only, replace 64 by128 and 2 by4, re-evaluate. Shared coefficient broadcast and PM/DM bank conflicts need testing. For DL/RV each row contains this return cost once. ER uses only the FIR portion plus service (C652–1048, optimized76–160 cycles/frame), with no HPF/LPF stages on its return. FIR may be offloaded only if accelerator deadline allows (see below); no offload assumed in these return estimates.

Half-rate core derivation (source-level ring R/W counts before compiler reuse, not instruction counts):

- Delay: 6 ring accesses (reverse1, forward2, D2 two, write1) + sine read; three source remainder expressions at20–80 cycles each, other core/phase/filter/fades90–170; optimized50–110 assuming precomputed reciprocal/DAG or bounded wrap (including after shrink and long modulation overshoot), not replacing arbitrary modulo with an unchecked mask.
- ER: 48 ring accesses (3 diffusers*3, injection1,30 weighted taps,8 output/history accesses), C3–5 per masked access +100–180 other, optimized1–2 +50–100 other.
- RV Default: 16 comb lines at20–36 C cycles/line +8 all-pass at13–24 +45–90 short delay/other +20–45 pre/wet/fade. Optimized9–16 per comb,6–12/AP,30–55 +15–30 other. 48 long ring R/W, 5 short-delay R/W, 2 PreDelay R/W. Can precompute gain*damping terms and pair independent banks, subject to numeric regression.
- Common RV: 7 all-pass, 2 damping, 2 modulated AP plus injections and output sums. Source R/W counts Hall96, Room104, Plate81, Spring99, Gate/Reverse95 (before reuse, excluding PreDelay2); C5–10 per access for constant non-power-of-two addressing +180–360 other +20–45 pre/post/wet/fades. Optimized2–4/access +80–160 other +15–30 wrapper. Room most expensive in this model, select **one** RV mode, never sum seven. Use actual LDR restricted counts as cross-check of structure only (e.g. Room934, Hall787 original instructions per tick, not core cycles). No equivalence of cycle cost asserted.
- Gate/FL/PH count existing detector/HPF/LFO/interpolation/AP loops; PH8 stages maximum observed wire4+v. Compressor includes sample logf and expf at80–250 cycles each C; optimized30–80 each is conditional on validated fast log/exp approximation or existing helper, not changing dB-domain recurrence. Clip divisions use same variable-divisor model. Tonal cascades are projected from recovered section counts, not full modules. Mono FL/PH/EQ/PR/GT/CM in this scenario, multiply as needed for stereo placements. FL table and small ring assumed fast; external access if placed outside SRAM is additional.

| Module / scope | Status | C-reference cycles/frame E | C %400 | Optimized target cycles/frame P | Opt %400 | Opt %450 | Basis |
|---|---|---:|---:|---:|---:|---:|---|
| Delay | connected | 779–1363 | 9.35–16.36% | 121–259 | 1.45–3.11% | 1.29–2.76% | 3 source runtime remainder expressions; reverse/2 taps/both feedback filters, phase and fades |
| ER | connected | 786–1288 | 9.43–15.46% | 133–278 | 1.60–3.34% | 1.42–2.97% | 30 weighted taps, 3 diffusers; stereo FIR64 return only; capture/publish/mix |
| RV Default | connected | 949–1610 | 11.38–19.31% | 215–423 | 2.57–5.07% | 2.29–4.51% | 16 combs +8 AP; includes short delay, predelay and fades |
| RV Hall | connected | 1044–1841 | 12.53–22.09% | 240–491 | 2.87–5.89% | 2.55–5.24% | common rotating ring; source R/W count before compiler reuse, includes pre/post and fades |
| RV Room | connected | 1064–1881 | 12.77–22.57% | 248–507 | 2.97–6.08% | 2.64–5.41% | common rotating ring; source R/W count before compiler reuse, includes pre/post and fades |
| RV Plate | connected | 1007–1766 | 12.08–21.19% | 225–461 | 2.69–5.53% | 2.39–4.92% | common rotating ring; source R/W count before compiler reuse, includes pre/post and fades |
| RV Spring | connected | 1052–1856 | 12.62–22.27% | 243–497 | 2.91–5.96% | 2.59–5.30% | common rotating ring; source R/W count before compiler reuse, includes pre/post and fades |
| RV Gate | connected | 1042–1836 | 12.50–22.03% | 239–489 | 2.86–5.87% | 2.54–5.22% | common rotating ring; source R/W count before compiler reuse, includes pre/post and fades |
| RV Reverse | connected | 1042–1836 | 12.50–22.03% | 239–489 | 2.86–5.87% | 2.54–5.22% | common rotating ring; source R/W count before compiler reuse, includes pre/post and fades |
| Gate | partial | 18–40 | 0.22–0.48% | 8–18 | 0.10–0.22% | 0.09–0.19% | one gain detector; includes output multiply |
| Compressor | partial | 190–560 | 2.28–6.72% | 75–195 | 0.90–2.34% | 0.80–2.08% | one log + exp per sample; optimized requires tested math implementation |
| Flanger | wire core | 45–90 | 0.54–1.08% | 20–45 | 0.24–0.54% | 0.21–0.48% | one mono core incl HPF, interpolation and ramp; LFO table in fast memory |
| Phaser (8 sections) | wire core | 99–177 | 1.19–2.12% | 44–88 | 0.53–1.06% | 0.47–0.94% | one mono core, max observed 4+v sections |
| Chorus (2 triangle taps) | wire core | 70–125 | 0.84–1.50% | 28–65 | 0.34–0.78% | 0.30–0.69% | mono HPF, 2 linear taps, phase/mix/ramp, two wet outputs; modes1/2 |
| Chorus x3 (3 sine taps) | wire core | 95–165 | 1.14–1.98% | 40–85 | 0.48–1.02% | 0.43–0.91% | 3 table reads, 3 linear taps, mono HPF and mix; modes3/4 |
| EQ (5 biquad + 2 first order) | projected | 110–200 | 1.32–2.40% | 45–85 | 0.54–1.02% | 0.48–0.91% | provisional cascade cost, mono |
| Preamp (6 biquad only) | projected | 108–192 | 1.30–2.30% | 42–78 | 0.50–0.94% | 0.45–0.83% | only reconstructed tone sections, mono; excludes nonlinear path |
| Master/Presence (per biquad) | projected | 18–32 | 0.22–0.38% | 7–13 | 0.08–0.16% | 0.07–0.14% | per section per channel; count/routing not closed |
| Amp static clip | partial | 30–100 | 0.36–1.20% | 12–30 | 0.14–0.36% | 0.13–0.32% | one nonlinear sample, not the entire amp |
| Output clip | partial | 30–100 | 0.36–1.20% | 12–30 | 0.14–0.36% | 0.13–0.32% | one channel nonlinear branch, not complete limiter/gain |
| Cab FIR accelerator host service | projected | 20–60 | 0.24–0.72% | 10–40 | 0.12–0.48% | 0.11–0.43% | staging and descriptors estimate; separate accelerator deadline, no ready C module |

Status "connected" = existing linked research C reference; "partial", "partial+return", "projected" = kernel or cost projection only. Neither implies target optimization implemented. Tremolo, Chorus, RF and unknown portions of Preamp/PA/Master have no defensible full-path count yet; TBD, not zero. Amp static clip is not a PA runtime. No independent Cab direct-FIR C implementation claimed.

## External memory sensitivity and transient cost

Long DL/ER/RV buffers cannot all be in internal memory with NAM. Current reference allocation: DL65536 + ER16384 + Default539728 + common RV196608 + pre-delay16384 + short delay256 + one shared sine65536 + FL2048 = 902480 float words = 3609920 bytes (~3.44 MiB), before metadata, NAM, FIR and other tables. Original storage retained, not an optimized memory plan. Only one RV mode active but both allocations currently retained, and fade/type clears have different semantics; overlay only after correctness review. NAM Full hot SRAM placement already uses two reserved 32768-word pools, see [production memory](../nam/production-memory.md). Do not promise internal placement for sine LUT or all filter histories.

Estimate **additional** effective core stalls per external logical access (including amortized bursts/overlap), not physical SDRAM timings: `delta=0,4,12,24 cycles/access` sensitivity. Long accesses per half tick in model: DL7 (including LUT), ER48, RV Room106; total 80.5 accesses/frame if all external, add322/966/1932 cycles/frame at4/12/24. Default50 external count excludes short delay. Real bank misses, controller arbitration, refresh and DMA can exceed these. FL external sine lookup adds separately, at least one per sine-mode tick; not included in combined scenario. Avoid random external reads by prefetching 32-frame contiguous tap streams into internal scratch when possible, using blockwise FIR/polyphase equivalence only after verifying held-sample response. Small states/tables in SRAM, SDRAM buffers via planned DMA, not blanket external placement. Cache/prefetch cost must be charged, not considered free.

Control paths excluded from steady-state estimates: sqrt/pow/exp/trig coefficients on SPI writes, LUT generation, type/Size and time changes, preset transfer, full buffer clears. Current C clears 65536 DL words or539728 Default words, and type change clears both long RV allocations (736336 words). Even at an illustrative one word/core cycle, Default clear takes1.35 ms at400 MHz, type change1.84 ms; actual SDRAM clear may be longer. These exceed the 0.667ms audio-block deadline unless split/deferred/hidden by state transitions. Need separate max transition-time measurement and nonblocking scheduling; don't just divide a rare clear over an arbitrary duration and call it realtime-safe.

## FIR accelerator separate resource

Original [FIR map](fir-ir-reconstruction.md): 4096+4096 cabinet and1024 amp, 24-frame batch. ADI [accelerator usage article](https://www.analog.com/en/resources/analog-dialogue/articles/leveraging-the-on-chip-fir-and-iir-hardware-accelerators.html) confirms four MAC units and independent DMA/pipeline modes; ADSP-214xx ACLK=PCLK=CCLK/2. Ideal peak = 4*PCLK (2*CCLK MAC/s); **arithmetic occupancy lower bound only**:
- cabinet4096: 196.608 MMAC/s,24.576% of peak at400MHz,21.845% at450.
- cabinet8192:393.216 MMAC/s,49.152% /43.691%.
- cabinet8192+amp1024:442.368 MMAC/s,55.296% /49.152%.
- six wet return FIR64 add18.432 MMAC/s if offloaded, plus transfer and latency overhead. Current estimate uses core SIMD instead.
- Core-only direct FIR minimum at ideal2 taps/core cycle is 2048/4096/4608 cycles/frame for those long cases before overhead; scalar C loop at 5–8 cycles/tap is prohibitive. Use separate accelerator budget, no assumption all arithmetic occupancy is achievable. Need 24- or agreed 32-frame actual accelerator timing incl. coefficient/input DMA, chunking >1024, restart and bus contention; core waiting counted as core cost if dependency stalls. Original FIR24 and NAM32 batch sizes are not assumed freely interchangeable. CAB staging row is provisional CPU service cost not measured.

## Combined planning scenarios

Example subset: Gate, Compressor, FL, PH8, 5-band EQ+HP/LP, six Preamp filter sections, DL, ER, one RV Room, CAB host staging; two master biquads and one clip per channel (four biquads/two clips total, **assumed** count). NAM assumed replaces old PA including its1024-tap FIR; Preamp tone retained as example, Cabinet8192 remains separate if model lacks cab. No double-count PA. Alternative if model includes cab: skip that cabinet workload and corresponding service; not assume for every NAM. These sums omit CH/TR/RF, unrecovered nonlinear/tone stages, additional stereo paths and transition spikes. Platform reserve200–500 cycles/frame (IRQ/DMA/SPI/mix infrastructure not already included) is an assumed planning allowance, not benchmark. External example4–12 cycles/access as above; do not treat as calibrated. With a 10% deadline margin (engineering target, not owner mandate), available total7500 at400MHz or8437.5 at450MHz/48k.

| Scenario | Cycles/frame | CCLK load 400MHz | CCLK load 450MHz |
|---|---:|---:|---:|
| recovered subset C | 3446–6344 | 41.35–76.12% | 36.76–67.66% |
| recovered subset optimized | 838–1790 | 10.05–21.48% | 8.93–19.09% |
| optimized + illustrative external penalty 4..12/access + platform | 1360–3256 | 16.31–39.07% | 14.50–34.73% |
| Full measured handler + optimized subset/ext (new dispatch extra) | 8361–9957 | 100.33–119.49% | 89.18–106.21% |
| Full measured handler + CAB host service only (contention extra) | 7211–7241 | 86.54–86.90% | 76.92–77.24% |
| Full 7000 goal + optimized subset/platform/ext | 8360–10256 | 100.31–123.07% | 89.17–109.40% |
| Lite scalar planning + C subset/platform/ext | 11968–21810 | 143.62–261.71% | 127.66–232.63% |
| Lite optimized planning + optimized subset/platform/ext | 3160–6756 | 37.91–81.07% | 33.70–72.06% |

Full measured handler already includes existing platform work, so only incremental legacy subset and illustrative external stalls are added; new dispatch overhead, contention beyond model and remaining modules are extra. At 400MHz/48k the optimistic complete known subset is effectively at the raw deadline, not at a safe 10% reserve; at actual DEV_BOARD Fs even the lower scenario exceeds budget. Cabinet-only host service is projected10–40 cycles/frame (not including stalls), therefore a realistic first integration candidate with Full. Full7000 goal + subset/platform/ext row remains the earlier hypothetical isolated-kernel model, not measured handler. Lite optimized scenario remains conditional on unmeasured Lite and all optimization assumptions. Priority Cabinet accelerator test, then quantify incremental return FIR and other effects, optimize/measure Lite. Do not conclude full chain fits until measured worst-case combined callback and accelerator deadlines.

### Cabinet with folded Full (dev baseline)

The 21489 FIRA has four MAC units at PCLK, 1024-word local coefficient and delay memories; long float FIR uses multi-iteration, not a 4096/8192-word local memory. [ADI datasheet](https://www.analog.com/media/en/technical-documentation/data-sheets/adsp-21483_21486_21487_21488_21489.pdf), [HRM FIR chapter](https://www.analog.com/media/en/dsp-documentation/processor-manuals/adsp1802-hardware-reference-manual-ug-2330.pdf). At CCLK400/PCLK200MHz:

| Mono cabinet | Ideal occupancy at 48k / DEV_BOARD | Ideal arithmetic time, 32 frames | Illustrative transfer+arithmetic time | Legacy-like SRAM words (32-frame windows) |
|---|---:|---:|---:|---:|
| 4096 | 24.58% / 25.00% | 163.84 us | 248.02 us | 8255 |
| 8192 | 49.15% / 50.00% | 327.68 us | 496.04 us | 16510 |

Illustrative timing uses the older ADSP-2146x [ADI worked throughput model](https://www.analog.com/en/resources/technical-articles/hardware-accelerators-sharc.html): 49+4N+B*(N/4+2) PCLK per 1024-tap chunk, B32; inferred per-sample term from published 512-tap example. Multiply by 4 or8 chunks; this is a sensitivity scenario, not the exact ADSP-21489 multi-iteration formula, a measured duration or guaranteed upper bound. Partial accumulation, DMA reload/restart, bus arbitration, wait states and descriptor layout can change it. Actual DEV_BOARD block655.36us. Parallel pipeline must consume previous FIR output while accelerator processes already-published NAM block, not run FIR synchronously after nearly full NAM block; add at least one 32-frame pipeline stage (~0.655ms at DEV_BOARD, 0.667ms at48k) and verify full latency/ownership. Two independent 8192-tap stereo cabinets exceed ideal FIRA arithmetic capacity on DEV_BOARD, whereas mono cabinet before stereo effects costs one convolution. Do not add a separate IR to existing amp_cab capture by default.

SRAM: [dev pinned MAP report](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/blob/0d772f8e36e10186d453fc68922d76080e070ba9/docs/nam/production-memory.md) free5804 words in Block2 rest with baked model, estimated18443 without baked fixture,31232 with cold staging moved to qualified SDRAM. A legacy-style 4096 section needs4096 coefficients+4127 input history+32 output=8255 words before descriptors/alignment/double buffering; two sections16510, leaving1933 words in 18443-word estimate before extras. Actual 24-frame legacy geometry and second-half alignment must be adapted and impulse-verified, not copied blindly. Keep NAM hot pools intact; plan dedicated SRAM bank placement and qualify cold staging separately. No new external hot-data claim.

Acceptance: measure FIRA completion time both alone and under full NAM load, max_handler_cycles delta and DMA/IRQ fault counters; inspect MAP; impulse test 4096 then8192 full FIR including split alignment; no busy-wait in audio ISR. Budget target measured added work <5485 cycles/block minus dispatcher overhead at current DEV_BOARD 10% reserve. Do not assume the previous 10–40 cycles/frame service estimate includes bank contention.

## Measurement gates to add as modules are finished

1. Keep measured, estimated, and optimized-target columns; update this model and relevant module documentation with input assumptions, channels, rate, enabled/worst branch, placement and exact commit. No percentage for an unrecovered entire module based solely on coefficient code.
2. Build small Release CCES benchmarks around isolated current C core and optimized candidate (do not revive retired NAM experiments). Use SHARC cycle counter/CCES Cycle Accurate Simulator over32-frame blocks, enough warmup/ring wraps and worst legal states, subtract harness overhead only if separately measured. Record min/avg/max cycles/block, not only average. Consume output/check state to prevent dead-code elimination. Inspect generated ASM for modulo, libm, register spills, SIMD, memory banks.
3. On target confirm CCLK/Fs, MAP and grade; measure with real SRAM/SDRAM, DMA/IRQ enabled, FIRA concurrent; compare standalone and complete32-frame callback. Include worst mode, stereo, Tails on/off, hold, preset/time/Type changes, cold/warm conditions and overrun counters. Separate sustained cost, burst deadline and switch/clear cost.
4. Only claim fit after numerical regression plus measured integrated worst-case deadline and memory fit. Do not spend extended regression time on unchanged RV merely to improve estimates; short checks for new optimizations, target benchmark when possible.

Baseline source: legacy-firmware-analysis `690fb53`; no DSP algorithm changes, no CCES/board test in this document milestone.

## Preset capacity and accelerator implementation priority (owner decision)

[Preset bank and accelerator plan](preset-memory.md): 32 MiB physical SDRAM on all three schematic variants; canonical Full N2P1 + 8192 float32 IR + 1 KiB =84348 bytes, all 100 Full slots use8.0441 MiB. Fixed 84 KiB slot option; separate 50 KiB staging and illustrative3.4427 MiB effect allowance. Keep hot working state in SRAM and qualify new external ranges, transfer/reset timing separately. Preserve Cabinet 8192 on FIRA as first Full coexistence test. IIRA is priority candidate for stationary parametric EQ/Preamp/Master/Presence cascades; benchmark B32 against core SIMD and under concurrent FIRA/NAM, preserve filter state/placement/latency. Short or dynamically modulated filters may favor core; IIRA timing is a separate resource, not assumed zero core/IO overhead. No row removed from core cost model until offload verified.

## Stage7J — ER full return correction

ER connected reference: 786–1288 estimated C / 133–278 optimized-target cycles per 48k frame (9.43–15.46% / 1.60–3.34% at400MHz). Removed four scalar or two paired first-order stages from ER only: original ISR126434..126462 calls FIR directly. Existing ring/SDRAM allowance unchanged. Known subset updated to 3351–6179 C / 798–1705 optimized before external/platform extras. No measured target cycles; disabled foreground skips ER core, FIR history still advances. See [Stage7J](er-port-reconstruction.md). Scenario table supersedes earlier rounded subtotal prose. FIRA Cabinet8192 and IIRA tone cascade recommendations unchanged.

## Stage7K — FL/PH wire cores

FL ID13 and PH ID6 now have isolated sample ports and restricted original-window comparison. Current estimate unchanged: FL45–90 C /20–45 optimized cycles/frame; PH8 stages99–177 C /44–88 optimized. At400MHz/48k FL0.54–1.08% /0.24–0.54%; PH1.188–2.124% /0.528–1.056%. One mono invocation; shared sine table in fast memory assumed, additional external lookup stall separately. LED/PWM and parameter writes not in steady core estimates, ISR gate/placement still to integrate. Original interpreted instruction counts FL57–65, PH76–112 for post-HPF/phase windows with abbreviated calls/epilogues are not measured cycles. No CCLK claims from instruction counts. [Evidence](modulation-port-reconstruction.md).

## Stage7L — Chorus normal modes

C70–125 / opt28–65 cycles/frame for 2 taps, C95–165 / opt40–85 for 3 taps; one 48k invocation, mono HPF, two wet outputs. 2/3 linear reads: each tap two ring reads, 1 write total; three sine reads for x3. C estimate assumes 10–20 HPF + 12–20 phase/triangle/geometry + 15–25 per interpolated tap + 12–25 mix/ramp/address; x3 adds LUT/index costs. Optimized assumes DAG/mask addressing and parallel arithmetic, hoisted controls. These are engineering ranges, not measured cycles. Detune and MidSide Dub excluded. Existing subset now includes x3 (not all four simultaneously): 3446–6344 C / 838–1790 optimized cycles/frame before extra external/platform. If tables external, add three accesses/frame (12–36 cycles/frame at illustrative 4–12 cycles/access) beyond scenario table. If ring external also add ring access sensitivity. Known reference memory allowance updated from 902480 to 1037648 logical float words (3.9583 MiB), including two additional 65536-word shifted sine tables and two 2048-word Chorus rings (second reserved for unresolved Detune). This is a conservative full-original geometry; one shared base table with masked shifted indices may replace two copies after exact table-generation verification. New total supersedes previous 3.4427 MiB baseline; see [preset memory](preset-memory.md). [Evidence](chorus-reconstruction.md). No new CCES/hardware test.
