# CP100FX NAM A2 binary container — N2 v1

## Scope

N2 v1 remains the reference/Lite host-file and candidate transport container for the A2 WaveNet weight stream understood by the independent CP100FX A2 reference. The host converter parses NAM JSON; SHARC does not parse JSON.

The .n2 file is an octet stream with little-endian fields and IEEE-754 binary32 payload. ADSP-21489 is configured with 32-bit addressable words (CHAR_BIT == 32), so the SHARC loader API intentionally consumes uint32_t words, not uint8_t/byte pointers. The SPI receiver must normalize the received transfer into the same 32-bit word values before calling the loader. This document does not define or change the shared STM32↔SHARC SPI command protocol.

## Supported model signature

The converter supports either a standalone WaveNet A2 model or an explicit A2 submodel selected from a SlimmableContainer.

Pinned model contract: NeuralAmpModelerCore 0.7.0, commit 98e6836298529c130241c3a54fc990a2c841f3ec.

- root/selected architecture WaveNet, sample rate 48 kHz;
- one layer array; mono input and condition;
- channels = bottleneck = 3 (A2-Lite) or 8 (A2-Full);
- exact 23-layer kernel and dilation arrays;
- LeakyReLU(0.01) on every layer;
- active ungrouped layer1x1, biased 16-tap layer-array head;
- no gating, secondary activation, FiLM, grouped convolution, condition DSP, post-stack head or nested slimmable configuration.

For a SlimmableContainer, --variant lite|full is mandatory. The converter validates strictly ascending finite max_value boundaries and requires the last boundary to cover 1.0. It examines the complete nested model documents and selects exactly one A2 submodel by its validated channel shape (3 or 8), not by its array position, filename, label or threshold alone. The selected nested model's own architecture, config, weights and sample_rate are used.

## Expected sizes

| Variant | Channels | Float32 weights | Payload octets | Total .n2 octets |
|---|---:|---:|---:|---:|
| A2-Lite | 3 | 1,871 | 7,484 | 7,524 |
| A2-Full | 8 | 12,146 | 48,584 | 48,624 |

## Host-file header

The host .n2 file is little-endian. Header size is exactly 40 octets (ten 32-bit fields). No padding or extension fields are permitted in v1.

| Word | File octet offset | Field | Value / meaning |
|---:|---:|---|---|
| 0 | 0 | magic | ASCII CPN2; numeric word 0x324E5043 |
| 1 | 4 | version | 1 |
| 2 | 8 | header_octets | 40 |
| 3 | 12 | architecture | 1 = A2 WaveNet |
| 4 | 16 | channels | 3 or 8 |
| 5 | 20 | sample_rate | 48000 |
| 6 | 24 | weight_count | 1871 or 12146 |
| 7 | 28 | payload_octets | weight_count × 4 |
| 8 | 32 | payload_crc32 | CRC-32/ISO-HDLC of payload |
| 9 | 36 | reserved | must be zero |

The payload follows immediately and contains the NAM Core weight stream as little-endian IEEE-754 binary32 values. The final stream element is the head scale.

CRC parameters match Python zlib.crc32: reflected polynomial 0xEDB88320, initial value 0xFFFFFFFF, final XOR 0xFFFFFFFF. CRC is calculated over the payload octets only, in file order.

## SHARC word representation

The target API is word-based:

- nam_a2_blob_inspect_words(const uint32_t *blob_words, size_t word_count, ...);
- nam_a2_blob_load_words(...);
- nam_a2_blob_crc32_words(const uint32_t *words, size_t word_count).

On ADSP-21489, word_count and capacities are counts of 32-bit addressable words. blob_words[0] must equal 0x324E5043; words 1–9 are the numeric header fields shown above. The payload begins at word index 10 and contains one 32-bit word per model weight. Header field payload_octets remains an octet count (weight_count * 4) for file-format compatibility.

CRC is calculated by processing each payload word's least-significant octet first, then bits 8–15, 16–23 and 24–31. This exactly matches the little-endian host-file byte sequence when each file group of four octets is assembled into the corresponding numeric uint32_t word. The SPI layer must preserve this numeric interpretation; its byte/bit lane order must be verified before transport is enabled.

The loader uses a 32-bit union to reinterpret each payload word as float. It checks sizeof(float) * CHAR_BIT == 32, which is correct both for ordinary 8-bit-byte hosts and for the SHARC's 32-bit addressable char model. It does not use uint8_t, byte pointer arithmetic or byte-counted memcpy.

## Host converter

Standalone WaveNet:

~~~powershell
python sharc-cces/source/nam/tools/nam_a2_convert.py input.nam output.n2
~~~

Slimmable A2 container:

~~~powershell
python sharc-cces/source/nam/tools/nam_a2_convert.py input.nam output-lite.n2 --variant lite
python sharc-cces/source/nam/tools/nam_a2_convert.py input.nam output-full.n2 --variant full
~~~

The converter uses only Python's standard library. It validates model topology, dimensions, sample rate, exact weight count, finite values and float32 representability before writing the output. A value too large to convert to Python float or binary32 produces a concise ModelError, not a traceback.

## Target loader and state binding

nam_a2_blob.c/.h performs allocation-free N2 validation and decode. It does not perform file I/O, SPI access, allocation or inference.

The reference supports two history binding APIs:

- nam_a2_ref_init() binds a single contiguous history block. Useful for host tests and A2-Lite.
- nam_a2_ref_init_segments() binds each of the 23 layer rings and the 16-tap head ring independently. This is required for the independent Full reference layout; optimized Full uses N2P1 and distinct fixed rings.

Each segment is caller-owned and validated against its exact expected word/float count. No state copying or runtime allocation is performed. See [A2 math](a2-lite-math-mapping.md) and [memory](production-memory.md) for segmentation and placement constraints.

## Tests and limitations

Host tests cover both model variants, N2 word decoding, CRC, invalid header fields, payload corruption, exact word count, insufficient capacity, segmented history and reset semantics. The local report has also confirmed numerical equivalence of the reference against the pinned generic Core implementation; rerun the documented host suite after code changes.

The word loader compiles with CCES 2.12.1 (Debug and Release) and decodes A2-Lite and A2-Full blobs in the ADSP-21489 simulator. It has not run on hardware, and the word assembly on the SPI receive path is unverified. No SPI transfer or audio callback integration is included in N2 v1.

## Optimized A2-Full

[N2P1](a2-full-n2p1-format.md) is the separately validated prepacked image for HX-style Full. N2 v1 loader does not consume N2P1. Retain N2 reference/Lite code and host tests; shared STM32 transport integration remains open.
