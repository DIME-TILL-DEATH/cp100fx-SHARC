# Stage7I — Delay/Reverb full-rate return and wire adapters

> Historical MONO firmware research, not a current implementation guide. Old research source paths, scripts, build commands and test results below describe the original investigation only; those files are not retained in dev. Maintained code and runnable tests: [effect-library](../../sharc-cces/effect-library/README.md). Current decisions: [library-decisions.md](library-decisions.md). Numerical estimates are not target measurements.

Pinned MONO LDR Git blob 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6. Complements [half-rate runtime](time-runtime.md) and [audio dataflow](audio-dataflow.md). Research code only; no CCES/production integration.

## ISR and foreground boundary

At parity B78E5=0, ISR126326..126335 captures B7E06/07 into D7EA/ED (Delay send). Foreground12AA5E calls Delay1270AB, ER12790D (enable-dependent) and Reverb12ACB7 with corresponding send pointers; publishes D7F0/F3, D7F1/F4, D7F2/F5 respectively. Both Delay and RV consume first input pointer A (Delay1270D4..1270DA, RV preamble), write two output pointers. Logical mono-in/stereo-wet, not physical L/R assignment. No explicit anti-alias decimation filter in these capture windows. At each full-rate frame return consumes last published sample, including the intervening odd frame: sample-and-hold, not zero stuffing. Exact asynchronous completion time, possible missed flag and shared-memory race behavior remain open.

## Return filtering

Delay A inline126335..126378: HPF C0044..46 with B7BC3/B7BC7 x/y history, then LPF C0040..42 with B7BC1/B7BC5. B inline126390..1263D8 analogous B7BCB/B7BCF and B7BC9/B7BCD. Reverb A helpers125F74 ->125FA2, B125F18 ->125F46; HPF C0054..56, LPF C0050..52. All use y=b0*x+b1*x1+a1*y1. The 48k helpers use literal96000=2*Fs; Delay12703E/127075 additionally compute separate half-rate feedback coefficients with literal48000 then call 128F01/128ED7 for full-rate LPF/HPF. Reverb helpers128EAD/128E83 directly set return coefficients. Same nominal frequency arguments 1000+19000*(1-v/127)^2 LPF and 20+980*(v/127)^2 HPF. Zero disables Delay feedback filter flag only; ISR return HPF and LPF are still evaluated. Do not conflate this already-cascaded original return with the owner-approved correction of original feedback overwrite.

Each filtered wet channel goes through common FIR12542A. Six state bases B7C64/B7CA6 (DL), B7CE8/B7D2A (ER), B7D6C/B7DAE (RV). Stride66 words: cursor at base, 64 samples base+1..64, extra word role not established. R4 input, R8 coefficient pointer C0000, R12 state base, stack count64. Zero cursor pointer initializes to base+1; overwrite oldest, advance circular cursor, store it; dot product of oldest-to-newest history against C0000..C003F. Coefficients copied as exact float32 values, word-FNV hash d11099b9. Sum1.00009697873611, peak coeff0.7291669845581055. Impulse from zero state returns coefficients in reverse order, peak index31 (not a measured end-to-end delay). Interpreter confirms output, history and pointer for 12 states.

## Mix and routing

Dry gain for both DL and RV, when enabled, is min(1,((127-v)/64)^2); disabled unity. Confirmed bounded windows DL12677E..126405, RV126745..126539, explicit normalized remainder and divisor64. DL wet min(1,(v/63)^2); RV wet 0.1 times that law, plus fade factors. Dry attenuation and wet addition are separate, not a constant-power mixer.

ER send captures (post-DL-dry + DLreturn_A) + DLreturn_B for both slots; ER return uses FIR64 only. RV send ISR1264B6..1264CF captures B7E06/07 after ER branch with both independent DL return slots added to each. Stage7J original-window tests supersede the earlier per-channel capture assumption. Sets foreground flag B78F1. RV dry applies only to B7E06/07 in final sum126536..126558, not again to Delay return:

    outA = postER_A*RVdry + DLreturn_A + RVreturn_A*B78D8
    outB = postER_B*RVdry + DLreturn_B + RVreturn_B*B78D8

B78D8 now has a verified .0001 per-frame increment when B78D7 nonzero and ramp<1; reset/flag owner sequencing remains open. Tremolo downstream and all alternative routes not integrated here.

## Reference API

legacy_time_ports.h (historical reference; not retained in dev: `../../sharc-cces/source/legacy_modules/legacy_time_ports.h`) joins previous half-rate references with 48k HPF->LPF->FIR return, capture/publish mailboxes and final sum. It includes ID8 positions0..13 and ID7 positions0..12, with raw position11/12 RV switches. Enable is explicit ID4 state (not parsed here). Valid-input-only API rejects unknown positions and invalid direction/type/time; not intended to reproduce invalid-wire behavior. Caller initializes state, valid Delay period, RV size/time/layout and filter coefficients before processing; for zero-initialized reference, set RV Size before selecting nonzero Type. No claim that this is original boot/preset order. Caller separately supplies raw override, alternate feedback and latch/ramp states and serializes access; no invented defaults or IRQ scheduler. Capture with actual parity0, call foreground only when it runs, call return on every ISR frame. Both original long allocations retained; no optimized memory layout proposed.

## Verification

verify_time_return.mjs (historical reference; not retained in dev: `../../sharc-cces/tests/legacy/verify_time_return.mjs`) executed against pinned LDR using limited VISA interpreter: FIR12 cases max0 (history/index too), first-order cascade12 cases (both RV and DL A; DL B symmetric static decode), dry12 cases and final mix4 cases, max2.1457672083613488e-8 for latter group. Explicit initialized state and window boundaries; no complete ISR simulation, exact ABI or 40-bit extended precision. Node CLI not separately executed. Short host test test_legacy_time_ports.c (historical reference; not retained in dev: `../../sharc-cces/tests/test_legacy_time_ports.c`) GCC C99 O2 and O1 ASan+UBSan both PASS4496: coefficient bit hash, full64-sample impulse, held-sample cascade, all27 wire positions, bounds/hold/mix, short512-frame Delay and per-type RV runs. Local header/test blob63ca933eef3a869893aa5c6e6c1f3c994850d37b/ac76e6f2246f5c9960af6f6ce07cc4ae615d99d6; local control/filter dependency subsets equivalent to repo definitions, existing core headers verified. Reduced verification per owner: no exhaustive sweep or new long impulse equality claim.

```sh
gcc -std=c99 -O2 -Wall -Wextra -Werror -ffp-contract=off -Isharc-cces/source/legacy_modules sharc-cces/tests/test_legacy_time_ports.c -lm -o /tmp/test_legacy_time_ports
/tmp/test_legacy_time_ports
node sharc-cces/tests/legacy/verify_time_return.mjs ../pangaea_cp100fx/src/application/Pangaea_CP100FX_1.ldr
```

## Remaining before integration

The audio equations and known control paths of both effects now have connected C references. Not a byte-identical rebuild: exact original math helpers, raw B7911/78266F/80A2F3 producer and override meaning, B78D8 update sequence, boot/preset initialization and asynchronous ISR scheduling still need targeted review. No target cycles, memory fit or audio tests. Keep production, STM32, NAM and base branch unchanged. Next investigate remaining mode/flag and ramp producers, finish ER runtime/return and remaining modules. Avoid repeating expensive full RV regression until changes need it.

Stage7J: [ER port / shared time-effect routing](er-port-reconstruction.md). Connected ID17 Mix/Size, FIR-only stereo return, actual disabled-foreground gating, dry/mix and B78D8 ramp. Corrected ER and Reverb send: each input adds both Delay return slots, final sum remains channel-local. Original restricted windows 56 cases max abs error 0. Updated compute model, host test source extended (new host build not run here). No production/NAM/STM32 changes.
