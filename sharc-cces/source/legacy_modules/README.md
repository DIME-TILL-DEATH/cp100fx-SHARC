# Legacy MONO reconstructed C modules

This directory contains a **research-only, compiled C99 reference library** for all recovered original MONO effect families. See [source completion](../../../docs/legacy_firmware/source-completion.md), [evidence index](../../../docs/legacy_firmware/README.md) and [potential defects](../../../docs/legacy_firmware/legacy-bugs.md).

Each effect now has a dedicated `.c/.h`: noise_gate, compressor, resonance_filter, flanger, phaser, chorus, tremolo, eq, preamp, power_amp, cabinet, delay, early_reflections, reverb, master_eq, presence. Shared DSP, time and FIR exchange utilities are separate; output clipping is separate. `legacy_amp_banks.c` is generated from the pinned original LDR and retains all 22 exact coefficient banks. Old grouped headers forward to `legacy_modules.h` for historical test compatibility; **link the library**, not standalone header-only code.

Caller owns state and valid preset initialization. Delay/Reverb/ER require half-rate foreground and 48k return scheduling, Chorus/FL/Tremolo require valid LUTs (shared factory available), Cabinet/PA take explicit accelerator returns. Do not call with uninitialized state/coefficients or assume original boot defaults. See each header for contracts.

```sh
make -C sharc-cces/tests/legacy test
make -C sharc-cces/tests/legacy sanitize
```

The previous header-only source and its evidence are retained in pinned history [0ec5f8a](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/tree/0ec5f8a4fa259ca672ca2a9cc020e571bac19b16/sharc-cces/source/legacy_modules). Algorithm bodies were preserved; no automatic bug fixes apart from the previously approved Delay correction. Source completion does not prove original FIRA alignment, target precision, full ISR, preset transitions or production deadlines. CCES excludes this directory in Debug, Release and SDRAM. Do not connect it to production without a separate integration decision.

**Host qualification:** all21 library sources and all23 C programs PASS at -O2 and ASan+UBSan in [run 51938973193](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/actions/runs/51938973193) on `93b4761`. No target/board claim.
