# CP100FX Spring Listening Lab (Windows / offline)

Uses the actual C library sources via a small native renderer; not a Python reimplementation of the effects. No CCES, FIRA, audio-device or production-framework dependency. Windows GUI uses Tkinter and winsound. Offline rendering avoids real-time audio-driver limitations. Linux/macOS CLI can also be used. No prebuilt Windows exe is supplied or tested at this milestone.

## Build and run on Windows

Install Python 3.10+ (with Tkinter and py launcher), CMake 3.18+ and Visual Studio 2022 Build Tools with **Desktop development with C++** (MSVC C11 support). Alternatively configure CMake with a compatible GCC/Clang Windows toolchain. From this directory in the checked-out repository:

1. Run build_windows.bat (builds native spring_render.exe and creates local .venv, installs numpy/scipy).
2. Run start_windows.bat (opens GUI).
3. Choose one or more dry WAV files, an optional original wet-only tank IR, and output folder.
4. Set Decay/Dwell/Tone/Drip/Tail level, IR taps, trim/fade, Mix %, tail seconds, and the original Legacy Time/Size separately. Render comparison.
5. Select an exported file in the list and Play (double-click also plays); Stop stops playback. This is whole-file playback from the beginning, not sample-aligned seamless A/B switching.

The application accepts mono/stereo WAV PCM or IEEE float supported by scipy.io.wavfile, resamples to 48000 Hz. Use clean dry guitar after amp/cab processing but without any reverb/delay, or the same DI for all. For each render, the excitation is L only: native LegacySpring receives duplicated L to make its old downmix equivalent, new Spring takes L, full convolution takes L. Original stereo dry is retained in the external mix. Use 6–10 s tail window for real IR depending on length. Do not compare at different input gain or guitar files.

## Variants / outputs

- LegacySpring (unchanged actual implementation, legacy Time and Size).
- Parametric (new full CPU module).
- Hybrid (same new module, selected short measured IR + dispersive tail).
- Full IR (offline FFT convolution reference, complete selected raw IR at 48k; not a firmware candidate, no synthesized decay/driver/tone). Hybrid/full skipped if no IR selected.
- Dry reference.

All native modes rendered at Mix=127 with 256-sample silent preroll, stripped after render so bypass fade is not included in the comparison. Rendered wet L/R remains native output (legacy stereo, new mono wet on both planes). External linear mix applies the same Mix % to every candidate; this is deliberately not the legacy wet/dry control law. Output folder unique per input and run, including raw float32 wet/mix files without normalization and PCM16 wet/mix listening files. Match wet RMS (optional, +/-18 dB cap) uses full rendered duration and full IR as reference if available, otherwise Parametric. This is a simple energy match, not perceptual LUFS; capped cases may still differ. One common attenuation for all listening WAVs including dry prevents peaks above 0.98. Raw float files are unclipped and can exceed unity. Listen at safe playback level. Blind labels A/B/C/D randomized independently per file; manifest.json maps labels to algorithms, records parameters, source paths, IR SHA256, raw peaks/RMS, matching gain, common gain and host elapsed render time (not SHARC cycles).

IR preparation: select L, antialias resample to 48k (scale by original Fs/48000 to preserve discrete convolution gain), trim explicitly in ms, apply explicit IR gain (no normalization), then resample 48→24k with factor 2, take 1..2048 causal taps, zero pad if needed, taper last fade_ms (at most half the window). Export prepared_early_24k.wav. A short IR may be insufficient if it has pre-roll or the first chirp exceeds window; inspect raw waveform/spectrogram, do not automatically remove first arrival. User can adjust trim/fade/taps and tail level, including zero tail for IR-only and zero drip for tail-only. Hybrid is not automatically fit to the residual measured tank; fit timing/energy/decay after listening. No substitute/synthetic IR supplied.

## CLI and regression

In PowerShell after Windows build:
```powershell
.\start_windows.bat --input "D:\Audio\muted.wav" "D:\Audio\chords.wav" --ir "..\..\experiments\spring\ir\raw\roland-re-301.wav" --ir-taps 1536 --tail-seconds 8 --blind
.\.venv\Scripts\python.exe test_spring_listen.py
```

Linux:
```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
python -m pip install -r requirements.txt
python test_spring_listen.py --renderer build/spring_render
python spring_listen.py --input dry.wav --ir spring.wav --output results
```

The test creates synthetic PCM16 44.1k input and synthetic stereo float32 96k IR, verifies both 4-mode and 2-mode output, blind labels and WAV shape/peak/finite values. See [reverb document](../../../docs/reverb.md) for validation results.

## IR import and embedded coefficient generation

See [raw IR acquisition](../../experiments/spring/ir/raw/README.md). Place original WAV there if redistribution-cleared; otherwise keep it local and select it through the GUI. No processing/normalization before upload. After choosing actual sounding profiles, export a single immutable header + provenance JSON using identical preparation:

```powershell
.\.venv\Scripts\python.exe export_ir_bank.py "..\..\experiments\spring\ir\raw\roland-re-301.wav" "..\..\experiments\spring\ir\prepared\roland_re301.h" --name roland_re301 --source-url "https://freesound.org/people/0e0/sounds/131034/" --author 0e0 --license CC0 --taps 1536 --trim-ms 0 --fade-ms 10
```

Example parameters are starting points, not chosen trim/length. Export does not install a bank into firmware; verify actual rights, capture and sound, then bind immutable coefficients by fx_reverb_spring_hybrid_bind_ir. Do not commit commercial/licensed-only raw IR, test guitar recordings without rights, output WAVs or virtual environments.


Rebuild after source updates. For the checked-in measured fixtures run `verify_ir_banks.py` and CTest; see [prepared fixtures](../../experiments/spring/ir/prepared/README.md). The GUI's RMS matching does not imply hardware headroom. The K table uses portable binary32 literals; keep strict floating-point settings.
