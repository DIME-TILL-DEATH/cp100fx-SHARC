# Handoff — feature/native-dsp-effects

Owner requested removal of integrated algorithms from the independent effect-library and native implementation in DSP framework. Base dev `094962c`.

- Seven native mono/stereo modules plus existing native Gate; retain former standalone wrappers as frozen host-only reference. Nine remaining independent effects; Cabinet FIR8192 is not the production IR4096/FIRA implementation.
- Preserve DSP3, slot routing, foreground/ISR publication, bypass and unchanged-block fault contract. No new effect, optimization or protocol changes.
- Check branch host CI, then CCES clean Release/Debug and MAP; actual target timing/listening and CPU admission remain pending. Do not merge unrelated Spring/Tone Stack work.
