# Frozen pre-migration FX reference

Source: dev commit `094962cfe65317529d20e50d7b89405303b4cd14`. Test-only former standalone APIs and headers, including the stereo Noise Gate reference. No files here are compiled in CCES. Native module regressions link the original reference wrappers against the production low-level kernels (the same arrangement as the pre-migration adapter tests); this is not an independent kernel implementation. Keep reference wrappers frozen; do not use them for new production development. The kernel mathematics were moved without changes. The remaining effect-library has no dependency on these files.

Compressor, Preamp and Power Amp reference wrappers were added at the owner-requested migration. Their logical byte controls use the common fx_u8 portability type; the arithmetic and bank words are unchanged. The control aliases are test-only. Preamp and Power Amp are CLASSIC-only and are not target optimization cases.
