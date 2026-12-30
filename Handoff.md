# Handoff — feature/native-dsp-effects

Owner requested native module migration and removal of standalone Cabinet, Presence and Output. Base dev `094962c`.

- Seven native mono/stereo modules plus existing native Gate; frozen host-only references. Six remaining independent effects. Cabinet uses native IR/FIRA; Presence and Output will use project-specific logic.
- Preserve DSP3, routing, control publication, bypass and unchanged-block fault contract. No unrelated Spring/Tone Stack changes.
- Check branch host CI, then CCES clean Release/Debug and MAP. Owner also requested one-run multi-module target benchmark; see follow-up task.
