# VST3 listening builds

Four separate 64-bit VST3 bundles, generic DAW parameter UI (no custom GUI): Classic Pitch, Poly Pitch, Poly Octaver, ADT. They compile the same independent C kernels as the host tests; no PC-only alternative DSP. Pin Steinberg MIT SDK at `3cdf9ca5d1f5b1b21e0a86832aa4abe55607bd96`, with recursive submodules. SDK and Terrarium license texts distributed with builds. No VST2.

- Use a **48 kHz session** for faithful hardware comparison. Other rates run nominal 48k kernels without resampling, so time constants, filter response and latency in milliseconds change. Do not compare at different rates.
- All effects use only input L. Pitch/octave output identical L/R (mono track layouts supported); ADT outputs original L and a single delayed R (mono-to-stereo or stereo track with L input only). Bypass preserves incoming L/R.
- Pitch: fixed Pitch in semitones, Mix, Mode (Fast/Medium/Slow); Whammy on selects Heel/Toe and continuous Expression. Map Expression using DAW automation/MIDI learn. Controls applied at automation offsets and chunks up to 32. No direct MIDI CC handler.
- Classic maximum wet tap age 4.04/10.04/20.04 ms; Poly fixed algorithmic delay 5.33/10.67/21.33 ms. The DAW is intentionally told 0 samples latency for real-time listening, not compensated mixing. Do not use parallel tracks as if time aligned. Poly keeps all three reference modes warm only on PC for quick A/B, crossfades mode changes; SHARC will use only one. This VST is not a CPU benchmark.
- Octaver: Dry, Down −1, Up +1. Voice levels can sum above unity, reduce levels/track gain before clipping.
- ADT: Tightness and Effect Level. Exactly one extra guitar. Use after amp/NAM/IR. No stereo input processing.
- State saves normalized parameters. No copy of delay history in presets. Native DAW generic parameter editor; e.g. REAPER FX window UI button / parameter list.

## Windows x64

Download the ZIP artifact `cp100fx-vst3-windows-x64` from the successful [Listening VST3 workflow](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/actions/workflows/pitch-vst3.yml). Extract, copy the four entire .vst3 directories (not just the DLLs) to `C:\Program Files\Common Files\VST3` and rescan plugins. Research-only, unsigned, not a production release.

Local build with Visual Studio 2022 and CMake 3.25+:

```powershell
git clone https://github.com/steinbergmedia/vst3sdk.git
git -C vst3sdk checkout 3cdf9ca5d1f5b1b21e0a86832aa4abe55607bd96
git -C vst3sdk submodule update --init --recursive
cmake -S effect-library/pitch/vst3 -B build-vst3 -G "Visual Studio 17 2022" -A x64 -Dvst3sdk_SOURCE_DIR="$PWD/vst3sdk"
cmake --build build-vst3 --config Release --target CP100FX_ClassicPitch CP100FX_PolyPitch CP100FX_PolyOctaver CP100FX_ADT
```

Compiler/packaging verification is separate from validator/DAW listening. Host tests and CCES qualification remain separate. Please compare DI at fixed level, ±1/2/5/7/12/24 st, low E/drop, chords, attacks, expression sweeps and ADT fold-down. No subjective quality or actual SHARC latency/CPU claimed.
