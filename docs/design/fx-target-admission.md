> **Historical design experiment, not implemented in dev.** The owner rejected the integration branch. APIs, global barriers, bank policies and tests described below belong only to that discarded experiment. Preserve ideas for future review; do not copy code or treat this as the framework contract. Current library is independent; current target budgets must be remeasured.

# FX resource admission and target qualification

Owner: DSP algorithms always calculated for nominal 48000/24000 Hz. DEV_BOARD physical rate 48828.125 Hz provides a stricter deadline; measured ISR telemetry remains based on actual hardware. Do not silently normalize measured cycles or change clock ownership. No current CCES or board access in this pass.

## Memory reduction before target placement

Default Reverb had 16*28778 +8*9910 =539728 float words reserved for individually padded comb/allpass lines, plus 196608 common-mode words and 16384 predelay words. New packed offsets are prepared from valid Size0..127; 16 comb and8 AP lines in ascending nonoverlapping order. Largest legal geometry is 223948 words, reserve225280 (220*1024); validate bases, lengths, total before publication. Default and common networks overlay a C99 union inside each bank, retaining separate predelay. All line arithmetic, gains, cursors and ordering unchanged. No malloc, no repartition or copy in audio; new geometry uses free bank.

| Large ring arrays | Previous words | New words |
|---|---:|---:|
| Default core | 539728 | 225280 |
| Common core | 196608 additional | overlaid |
| Pre-delay | 16384 | 16384 |
| One RV bank (large arrays only) | 752720 | 241664 |
| Two RV banks (large arrays only) | 1505440 | 483328 |

68% smaller, about1.84 MiB for two banks (32-bit samples) instead of5.74 MiB. Plus metadata, short/return buffers, controls. DL+ER union alternative uses 65536+16384 ring words. New host test checks all128 Size geometries; dense reference compares 5 geometries x40000 ticks x2 outputs plus state, exact expected comparison, CI result PASS (see below). All modes remain available. No assumption that host byte layout equals CCES word layout.

## Target memory and accelerator milestones

- Current compact Gate/PRE/POST remains single state per slot. Do not add host dual-state arrays to SRAM without MAP; prior [NAM MAP](../nam/production-memory.md) is historical and has a limited Block2 remainder, not free memory guarantee. Check real default, Gate, Slots builds and measured stack high-water.
- Spatial rings need a dedicated external SDRAM NO_INIT allocation outside the existing 12800-word cold NAM window, initialized/tested after SDRAM power-up; do not extend memory.ldf or reuse NAM hot pools blindly. Separate bank lifetime/free and capacity checks for DL+ER/RV. One bank is sufficient for ordinary processing; overlapping tail/type transition requires explicit second bank and worst-case cycle admission. Tails continue until quiet, no automatic audible cutoff; UI can force Tails Off. If target cannot admit two, queue structural transition until first tail ends or use explicit hard-fade policy, never overrun ISR.
- Cabinet host has two IR banks (2*8192 taps) and shared stereo history (2*8192 samples): 32768 float words total before overhead. Target needs FIRA implementation; do not run direct 8192*2 MACs/frame in production. For mono NAM output, a mono FIR result can be duplicated before POST stereo processing; do not collapse genuinely stereo signals without an explicit channel contract. Original 24-frame FIRA exchange and current 32-frame graph differ. First qualify impulse at taps0,4095,4096,8191, every block phase, continuous input, dry/wet and bank swap. Verify hardware completion/timeout, DMA ownership, alignment, ring cursor, latency and cache/port contention on board. No unverified register writes in this branch.
- IIRA DF-II cascade conversion must match sign/packing and actual state mapping; use unit impulse, sine sweep, control step and bypass. Evaluate whether accelerator setup overhead beats CPU for short cascades. Avoid using IIRA for RF's sample-varying filter without evidence. FIRA/IIRA arbitration with NAM/SPORT needs measured worst case, not theoretical free MACs.
- Full preset resource loader: current NAM N2P1 loader already validates CRC and installs slices into fixed single hot bank. To replace it, acquire only after hard OFF; hold old model or dry path during validation, do not overwrite active SRAM. A true all-resource commit needs staged NAM activation not auto-enable after install, IR token, global transaction and agreed transition policy; cannot claim instant wet switch with a single hot bank. Keep existing SPI wire unchanged until both repos agree. 
- CCES and physical acceptance: compile all target candidates, inspect MAP and LDF placement, measure ISR max at real DEV_BOARD rate with existing direct telemetry, test transitions and tails, then MONO listening and hardware accelerator measurements. No CCES compilation, FIRA/IIRA programming or physical measurements performed here.

Host profiles and source changes are regression evidence only. Neither external hot SDRAM throughput nor simultaneous two-bank tail processing has been admitted on target.

## Verified host result

Host qualification of `3b2ce7a`: [run 51948473624](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/actions/runs/51948473624), job 160614748939, all four profiles PASS normally and under ASan/UBSan; existing NAM lifecycle tests PASS. Packed Reverb validates all128 sizes, max223948 packed words, 969164-byte host legacy_rv_port; 5 geometries x40000 ticks x2 outputs (400000 exact dense-oracle comparisons per build), matching final state cursors/history. All seven RV modes nonzero wet impulses. Delay fixed-head crossfade/queued time, Delay and RV tails after bypass, re-enable with history, retiring-bank release, atomic READY/reject/commit, inactive IR token and active host slot transitions verified. No target build, measured cycles, FIRA/IIRA, full NAM/IR preset transport or listening qualification. All sound calculations remain nominal 48/24 kHz, actual hardware telemetry unchanged.
