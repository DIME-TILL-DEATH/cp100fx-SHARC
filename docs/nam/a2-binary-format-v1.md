# CP100FX NAM A2 binary container — N2 v1

## Scope

N2 v1 is a transport/storage container for the A2 WaveNet weight stream understood by the independent CP100FX A2 reference. The converter runs on a host PC and parses the NAM JSON. The SHARC receives a fixed-size header and float32 payload; it does not parse JSON.

This is an initial compatibility format, not a finalized STM32↔SHARC transport protocol. Do not change the existing SPI protocol or enable model streaming until both repositories are updated together.

## Supported model signature

The converter mirrors the strict detector in NeuralAmpModelerCore 0.7.0, pinned at commit 98e6836298529c130241c3a54fc990a2c841f3ec:

- root architecture WaveNet, sample rate 48 kHz;
- one layer array; mono input and condition;
- channels = bottleneck = 3 (A2-Lite) or 8 (A2-Full);
- exact 23-layer kernel and dilation arrays;
- LeakyReLU(0.01) on every layer;
- active ungrouped layer1x1, biased 16-tap layer-array head;
- no gating, secondary activation, FiLM, grouped convolution, condition DSP, post-stack head or slimmable configuration.

Weights remain in the exact NAM Core stream order. The current portable reference binds offsets into this stream; no target-side repacking is required. The converter rejects unsupported configurations rather than guessing from model name or filename.

Expected stream sizes:

| Variant | Channels | Float32 weights | Payload bytes | Total N2 bytes |
|---|---:|---:|---:|---:|
| A2-Lite | 3 | 1,871 | 7,484 | 7,524 |
| A2-Full | 8 | 12,146 | 48,584 | 48,624 |

## Header layout

All header fields are 32-bit words, little-endian. The header is exactly 40 bytes (10 words). No padding or extension bytes are permitted in v1. The first four bytes are the ASCII magic; all remaining fields are unsigned 32-bit integers.

| Word | Byte offset | Field | Value / meaning |
|---:|---:|---|---|
| 0 | 0 | magic | ASCII CPN2 |
| 1 | 4 | version | 1 |
| 2 | 8 | header_size | 40 bytes |
| 3 | 12 | architecture | 1 = A2 WaveNet |
| 4 | 16 | channels | 3 or 8 |
| 5 | 20 | sample_rate | 48000 |
| 6 | 24 | weight_count | 1871 or 12146 |
| 7 | 28 | payload_bytes | weight_count × 4 |
| 8 | 32 | payload_crc32 | CRC-32/ISO-HDLC of payload only |
| 9 | 36 | reserved | must be zero |

The payload immediately follows the header and contains the NAM Core weight stream converted to IEEE-754 float32. The final stream element is the head scale, matching Core's weight loader. CRC parameters match Python zlib.crc32.

## Host converter

From sharc-cces/tests/nam/ or any working directory:

~~~sh
python3 sharc-cces/source/nam/tools/nam_a2_convert.py input.nam output.n2
~~~

The converter uses only the Python standard library. It validates model topology, dimensions, sample rate, exact weight count, finite values and float32 representability before writing the output.

## Target loader

nam_a2_blob.c/.h provides allocation-free validation and decode helpers:

1. nam_a2_blob_inspect() validates magic, version, header, architecture, channel count, sample rate, lengths, reserved field and CRC.
2. nam_a2_blob_load() decodes little-endian float32 values into caller-owned aligned storage.
3. The caller passes the decoded weights to nam_a2_ref_init() with the matching history storage.

The loader performs no file I/O, SPI access, allocation or inference. Call it only after the complete blob has arrived in memory and before audio processing starts. The actual SPI transport and STM32 handoff remain unimplemented.

## Tests and limitations

Host tests cover Lite/Full format generation, header fields, CRC, invalid model shapes, payload bounds and float decoding. They do not prove numerical equivalence with NeuralAmpModelerCore. Core golden-vector comparison remains a required next validation gate before treating the C reference as numerically authoritative.

No claim is made that the portable C reference or N2 loader has been built with CCES or run on ADSP-21489 yet.
