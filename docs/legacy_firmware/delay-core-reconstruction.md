# MONO Delay — stage 7B, sample processing trace

> Historical MONO firmware research, not a current implementation guide. Old research source paths, scripts, build commands and test results below describe the original investigation only; those files are not retained in dev. Maintained code and runnable tests: [effect-library](../../sharc-cces/effect-library/README.md). Current decisions: [library-decisions.md](library-decisions.md). Numerical estimates are not target measurements.

Original LDR blob 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6. Companion [control laws and timing](delay-reconstruction.md). Local static SW decode with U2 as comparison, not executed original code. Address notation SW instructions/DM normal words. Foreground nominal 24k, allocated 65536 float32 words at77264C..78264B; active period N=772631=24*time_ms (max65520).

## State and fractional reads

| DM | Role |
|---|---|
|772631/32|active N / second tap offset|
|772633/34|modulation width / phase step|
|78264C/4D|two wet output states|
|78264E/4F|selected first tap / second tap|
|782650/51|feedback sample / reverse sample|
|782653/54/55|forward cursor / reverse cursor / phase|
|782660/61|direction / time-change hold flag|
|782662/63/64|fraction / modulated position / integer position candidate|
|77262E/2F|feedback coefficient / input fade|
|772630|D2 volume|
|772635..38|two tap pan pairs|
|772639/3A|tails switch / tail fade|
|77263B/3C|HPF/LPF enable|
|78265F|wet coefficient|

1270AB..127337 is Delay processing window. 1270D4..127122 updates phase, resets after >1, samples 65536-word sine table66002A with index scaled by 65535, forms modulated position forward+width*table. Exact generation/normalization of the table and boundary precision open. Pending time-change path around12712B holds prior sample output rather than updating ring normally; exact transition and preset side effects still open.

1271ED..127214 and1272B5..1272DB call helper12D924 twice per interpolated tap, with N and neighboring positions; helper strongly resembles unsigned remainder via reciprocal/quotient correction, exact ABI/edge behavior not yet interpreter-tested. Mathematical reading is linear interpolation between positions i mod N and (i+1) mod N with same fractional part; second read offset772632. N is active modulus, not the physical 65536 mask. 1272E6..1272F8 suppress D2 when offset=0 or offset=N. Forward index increments and wraps at N; reverse decrements, reload N at zero (127317..127337). Preserve active range and reset sequencing, don't simply use 16-bit ring wrap.

## Reverse window: three independent fades

SW1271D7..127248:
- 1271D7 load reverse cursor; 1271DF..1271E4 difference from forward cursor, integer ABS (0183 0000), read reverse sample. 1271E5..1271F2 compare gap against128, multiply by gap/128 for gap<=128 (0x3C000000).
- 127217 LSHIFT reverse cursor -7 and conditionally execute 127222..127230: for reverse<128 multiply by reverse/127 (0x3C010204).
- 127231..127248 compares unsigned N-128 against reverse cursor; when reverse>N-128 multiply by (N-reverse)/128. For N<128, unsigned subtraction wraps, so this last condition is false on valid reverse positions. Do not replace with a symmetric generic crossfade.

The fades multiply if their ranges overlap. The original U2 source has a different reverse path; CP behavior must follow these instructions. No original reverse sample sequence has been executed.

## Feedback filter routing — important CP/U2 difference

At127214 reverse sample is saved to782651. Forward interpolation completes at12721D/12721F and is saved to782650. 12724B..127254 direction chooses reverse or forward into F5. 127255 onward stores selected first tap78264E.

- HPF enabled77263B: 127260..127282 reads C005C/5D/5E; consumes raw selected F5, updates x states782658/59 and y states78265C/5D, writes result782650.
- LPF enabled77263C: 127285..1272B4 reads C0058/59/5A, consumes same raw selected F5 (not HPF result), updates separate x782656/57 and y78265A/5B, overwrites782650.

Hence in this foreground path, both enabled means LPF wins the feedback result while HPF history still updates. Neither enabled means feedback remains forward interpolated tap even in reverse mode. Raw first-tap F5 remains for pan mix. This is NOT a normal serial HPF→LPF cascade; U2 routing must not be copied. Additional ISR filtering still requires exact dataflow follow-up.

## Write/mix/enable

1272DD..127315 uses pan pairs772635/37 and772636/38 and D2 volume772630. Logical output state is raw first tap times pan1 plus second tap times pan2 and D2 volume. 127302..127317 uses input*77262F + feedback sample782650*77262E for ring write; no explicit U2-style int16 normalization or feedback softclip in this observed CP span. Output stores78264D/4C and cursor updates at127317..127337. Physical L/R naming and additional downstream gains still require caller trace.

127135..127149 multiplies wet states by 78265F and current tail fade77263A. Enable B7905 branches at127153. Enabled input fade rises in steps .001 to around unity, tail fade set unity; disabled input fade falls .01, tails-disabled path clears the allocated 65536-word ring at1271C5..1271CD and tail fade falls .01. Tails switch772639. Exact compare endpoints, hold/clear order and whether caller gates invocation need a dedicated CFG/state test. These are observations of constant steps and branch paths, not a complete tick contract.

## Remaining work

Implement an isolated core accepting explicit fractional modulation position and control values first; then add phase table generation, full enable/time-change/tails state machine after operand and branch verification. Compare forward/reverse/feedback/filter/pan fixtures with original parcels and long impulse sequences. Do not make a conventional Delay implementation and call it legacy-equivalent. No new C implementation, runtime test, CCES build or production changes in this checkpoint.

## Stage7C — owner-approved correction and restricted original comparison

Owner explicitly requested correction of the HPF/LPF overwrite defect. The **ordinary reconstructed core uses HPF→LPF serial feedback**. Preserve original overwrite only via the explicitly named diagnostic entry. No filters: preserve forward tap feedback even in Reverse mode. HPF only / LPF only: original behavior. Both: LPF consumes HPF output, both histories update, raw pan taps unchanged. No unrelated bug fixes inferred from this authorization.

legacy_delay_core.h (historical reference; not retained in dev: `../../sharc-cces/source/legacy_modules/legacy_delay_core.h`): explicit position/fraction and current gains, two interpolated taps, three reverse fades (including unsigned short-period behavior), independent filter states, D2 suppression at 0/N, pan and ring write. A=pan1 DM772635, pan2 DM772636; B=772637/38. A/B names do not assert physical channel labeling. Forward cursor beyond new N after time shrink is written once then wraps. Reverse setter resets cursor to zero; normal core reverse cursor in [0,N). Delay filter helpers SW12703C/127075 use 2*pi and **48000** (0x473B8000 = 2*24000), not 96000 used by 48k modulation effects. HPF stores C005C/5D/5E; LPF C0058/59/5A. Algebraic coefficient equations with ordinary division replace original reciprocal approximation. Keep original input fade/phase/tails outside this core.

verify_delay.mjs (historical reference; not retained in dev: `../../sharc-cces/tests/legacy/verify_delay.mjs`) restricted interpreter of actual SW1271D7..127337, starts with explicit R4/R6 position, F7 fraction, F9 input, F10 unity, R11 forward cursor, F3 unsigned float-conversion bias, M5/6/7 ABI. Decodes tested compute/move/branches and two delay slots, models LEFTZ SV for zero operand (LEFTZ returning32 sets SV; do not confuse SZ); abstracts four calls to 12D924 as R1=R4%R8, checks divisor, call return labels and arguments; does not execute helper internals or stack prologue. Stops on branch to127135 before wet/tail wrapper. Strict initialized-DM reads, unsupported ops rejected. Synthetic finite ring/filters; JS tool execution on pinned LDR:
```json
{"cases":40,"max":3.0965266129001634e-8,"fixture":{"params":{"N":240,"w":10,"r":8,"k":238,"frac":0.25,"offset":60,"reverse":1,"hp":1,"lp":1},"act":[0.0005194921395741403,0.0005194921395741403,-0.334745854139328,0.027188319712877274,-0.14046338200569153,-0.07992342114448547,0.14907559752464294],"error":1.0018759682983713e-8,"steps":126,"calls":[238,239,298,299]},"outputs":["reverse","first","second","feedback","A","B","ring_write"]}
```
Both directions × all four filter enables × five position/period configurations (including N24, N65520, D2=0/N, forward outside N after shrink). Compares seven audio/state results, active cursors, filter output history and all four helper arguments. 40-bit extended precision, exact remainder helper, phase generation, wrapper and original target not verified. CLI for local reproduction (Node wrapper not executed here):
```sh
node sharc-cces/tests/legacy/verify_delay.mjs ../pangaea_cp100fx/src/application/Pangaea_CP100FX_1.ldr
```
Host C99 test (historical reference; not retained in dev: `../../sharc-cces/tests/test_legacy_delay_core.c`) actually compiled/run with GCC -O2 -Wall -Wextra -Werror -ffp-contract=off, and separately -O1 -g -fsanitize=undefined,address. Both PASS 34536 checks, 128 UI coefficient settings x2 filters, same 40 configurations, explicit LDR-window fixture, complete state equality for zero/one filter, changed feedback with both, 8192-sample corrected impulse against independent double recurrence. Tested header blob1844cb2545b82feccffb72c4cc61af271584d3be, test b4d145a4e966a59186d162e9435278d46f2bc46f. Corrected impulse DC feedback removed, unlike original LPF-only overwrite. No claim measured board sound or exact target precision. No production integration.

Remaining: verify phase LUT and position conversion, wrapper enable/hold/tails exact ordering, low/high byte time changes and full integration. Core accepts already-valid controls and position; no runtime validation/IRQ protection in research header. Next Reverb mode-by-mode.

Stage7H: [Delay/Reverb half-rate runtime and control completion](time-runtime.md). Default negative gain and exact line layout, Delay phase/hold and compensated D2, ordinary/override wet and Tails transitions, isolated combined C runtime. Reduced original-window checks and host PASS461249. Tail wire0=On; nonzero=Off. Original 48k return/send, final mix, full command adapter and target precision remain open.
