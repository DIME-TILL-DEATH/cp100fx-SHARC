# Current decisions after reverse engineering

- Recreate characteristic sound, not bit parity. Independent caller-owned modules; immutable shared constants and pure helpers only. Owner-authorized EQ/modulation modules and Gate are native in the common A2-Full framework; integrated algorithms no longer live in the independent library. Remaining effects require separate authorization.
- Nominal 48000 Hz / 24000 Hz for algorithm calculations. DEV_BOARD actual 48828.125 Hz is a stricter realtime deadline; report actual DSP telemetry unchanged.
- Delay time changes via fixed-head crossfade, no pitch sweep; tails for Delay and Reverb. Host implementations exist; target memory and timing not qualified.
- Preset configuration commits at audio block boundary; full NAM/IR resource transaction still future work. Early estimates are historical; see the [STM32 persistent-storage design](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/blob/dev/docs/preset-persistent-storage-design.md) for the current 99-position bank proposal. Physical 32 MiB SDRAM capacity not equivalent to qualified allocator.
- Current A2-Full fixed slot order and DSP3 ABI supersede the preliminary profile; see [framework](../dsp-module-framework.md) and [SPI](../spi-control.md). RV reserved, other algorithms still standalone. Use the native IR4096/FIRA module for cabinet; the standalone Cabinet, Presence and Output implementations were explicitly discarded by the owner. Evaluate IIRA for stationary biquads, measure actual contention.
- Library tests 17 isolated effects normal and ASan/UBSan PASS in source branch CI 51950842064; no CCES/board/audio qualification. No prior experiment test is a qualification of dev.

- Owner decision: retain technical findings in this directory and the maintained effect library only; delete obsolete research and rejected integration branches without archival tags. Historical source/test names are not dependencies. Current dev CI [CI dev run 51956459558](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/actions/runs/51956459558) (commit d261f4d) completed SUCCESS; host only.

- Owner decision: Compressor, Preamp and Power Amp moved to native framework modules. Compressor joins batch performance optimization. Preamp and Power Amp are CLASSIC-only and require no performance optimization; preserve the reconstructed algorithms and all original Power Amp bank words. Host regression retained; no A2-Full admission or DSP3 mapping. Only Delay and Reverb remain in the standalone library.

- Early Reflections moved to native stereo spatial ops, preserving the dual-voice/tail algorithm. TestBench uses two externally allocated rings, SRAM metadata; no production graph or memory admission decision yet.
