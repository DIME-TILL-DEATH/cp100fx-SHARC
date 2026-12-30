# NAM reference implementations (host only)

- nam_a2_ref.c/.h: independent Core-order Lite/Full reference and segmented history oracle.
- nam_a2_scalar.c/.h: scalar baseline for future Lite/reference, not real-time Full.
- nam_a2_blob.c/.h: historical N2 v1 reader; paired with tools/nam_a2_convert.py at repository root.

Preserved for regression and future work; not part of the production folded pipeline. Debug, Release and SDRAM exclude the entire reference directory. The opt-in ASM comparisons in ../pipeline are separate and remain buildable.
