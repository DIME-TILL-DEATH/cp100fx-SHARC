# Current decisions after reverse engineering

- Recreate characteristic sound, not bit parity. Independent caller-owned modules; immutable shared constants and pure helpers only. No Audio ISR registration, slots, preset manager or framework adapters until explicit owner instruction.
- Nominal 48000 Hz / 24000 Hz for algorithm calculations. DEV_BOARD actual 48828.125 Hz is a stricter realtime deadline; report actual DSP telemetry unchanged.
- Delay time changes via fixed-head crossfade, no pitch sweep; tails for Delay and Reverb. Host implementations exist; target memory and timing not qualified.
- Preset configuration commits at audio block boundary; full NAM/IR resource transaction still future work. 100 presets with IR8192 and provision for A2 Full; 1 KiB other data. Physical 32 MiB SDRAM capacity not equivalent to qualified allocator.
- Preliminary Full profile Gate, NAM, IR and selectable PRE/POST (CM/RF/CH/FL/PH/EQ), spatial DL+ER or RV. No fixed graph or ABI yet. Evaluate FIRA for cabinet and IIRA for stationary biquads, measure actual contention.
- Library tests 17 isolated effects normal and ASan/UBSan PASS in source branch CI 51950842064; no CCES/board/audio qualification. No prior experiment test is a qualification of dev.

- Owner decision: retain technical findings in this directory and the maintained effect library only; delete obsolete research and rejected integration branches without archival tags. Historical source/test names are not dependencies. Current dev CI [CI dev run 51956459558](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/actions/runs/51956459558) (commit d261f4d) completed SUCCESS; host only.
