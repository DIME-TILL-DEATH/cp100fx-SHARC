# MONO Delay — stage 7B, sample processing trace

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
