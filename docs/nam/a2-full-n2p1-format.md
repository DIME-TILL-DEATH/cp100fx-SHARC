# N2P1 — A2-Full segmented model image v1

Host little-endian octet stream for the HX-style 8-channel/23-layer ADSP-21489 kernel. Different from [N2 v1](a2-binary-format-v1.md) Core-order reference container. Prepack on PC; production transport not yet integrated.

| Word index | Field | Fixed profile |
| ---: | --- | --- |
| 0 | Magic | ASCII N2P1 = 0x3150324E |
| 1 | Version | 1 |
| 2 | MODEL word address | 0xC0100 |
| 3 | Segment count | 25 |
| 4 | Ring count | 25 |
| 5 | Payload length in octets | 50528 |
| 6 | CRC32(payload) | reflected IEEE, init/final XOR 0xffffffff |

Header 28 octets / seven words. Payload: each segment [base address,count in 32-bit words, count data words]; then 25 ring descriptors [base,count], no ring data. Fixed image 12639 words / 50556 octets. SHARC receives numeric 32-bit words, CRC consumes low octet first. STM32 uses [SPI v1](../spi-control-v1.md), LE.

Segment 0 MODEL 568 words; segment 1 rechannel 8 + head 128 + guard 2 =138; segments 2..24 layer weights 64*K+80 each, last extra guard pair. Four adjacent output pairs each K*8 interleaved weight pairs + guard pair, then four residual pairs (8 coefficients and bias). Mixin/bias in descriptor; head [tap][channel]. Ring descriptors head 128, 23 histories ((K−1)d+1)*8, terminal 8. Packer assigns opposite banks and even addresses. Pools 0xB2000..0xB9FFF, 0xE0000..0xE7FFF; MODEL/head 0xC0100..0xC03B7, head 0xC0338.

MODEL words 0..10: channels, layers, table pointer (MODEL+11), rechannel, head weights, scale float bits, head base, length, write pointer, spare, head bias float bits. Table: initial 5-word ring descriptor [base,length,step,write pointer,spare], then 23 repetitions [K*8, −(K*8+1) as uint32, weights pointer, 16 mixin/bias words (mixin even/odd, bias even/odd for each pair), next ring descriptor]. Step words =2+8*(K−1)*(d−1), terminal=2. Header/table 11+5+23*24=568 words, aligned head follows. Reset clears and rewinds.

[Packer](../../sharc-cces/source/nam/tools/nam_a2_full_pack.py): `python sharc-cces/source/nam/tools/nam_a2_full_pack.py input.nam -o output.n2p1`. Accepts .nam or nam2c header, selects 8ch WaveNet in SlimmableContainer; fixed length/channel/placement checks, not full topology/finiteness/uniqueness validator. Validate A2-Full input with strict N2 v1 converter before deployment (explicit --variant full for container), harden production input validation. CRC detects corruption, not authenticity.

[Loader](../../sharc-cces/source/nam/pipeline/nam_pipeline_loader.c) validates header/CRC, complete ranges and non-overlap, fixed topology/descriptors and bank separation before writing segments. The [application workspace](production-memory.md) must be obtained via `nam_pipeline_staging()`. The loader requires that exact pointer, 12639 words and exclusive ownership. Normal load prepares folded layout once in SRAM after validation and copy; canonical N2P1 is unchanged. Comparative builds load raw and prepare explicitly. Reset mandatory after successful load. Host regression covers a synthetic load, length, CRC and address rejection. [Isolated trained parity](trained-abi.md) and [real audio folded-only execution](audio-isr.md) passed for tested models. [Dynamic SPI activation](../control-architecture.md) uses incremental copy and ring reset under exclusive ownership. Hardware qualification with live SPI remains open.
