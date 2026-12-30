# Third-party notices

## hx-stomp-nam

The A2-Full SHARC SIMD pipeline and model-layout packer in this repository are
adapted from the following GPL-3.0 project:

- Author: [nocaseguy](https://github.com/nocaseguy)
- Project: https://github.com/nocaseguy/hx-stomp-nam
- Upstream files:
  - `src/sharc/nam_a2_simd.asm`
  - `tools/sharc/nam_pack.py`
- Adapted CP100FX files:
  - `sharc-cces/source/modules/nam/pipeline/nam_a2_full_pipeline.asm`
  - `sharc-cces/source/modules/nam/pipeline/nam_process.inc`
  - `sharc-cces/source/modules/nam/pipeline/nam_fast.inc`
  - `tools/nam_a2_full_pack.py`

The adaptation retains the upstream special dilated-ring layout, PEx/PEy
paired output scheduling, fused residual-to-next-ring write, activation/head
schedule, and pair-major weight packing. CP100FX-specific changes include the
ADSP-21489 target profile, linker memory pools, N2P1 segmented image output,
and integration with the CP100FX A2-Full topology.

The adapted material is distributed under GNU GPL version 3 only. See
`LICENSE`. Upstream copyright and license notices are preserved where present.
