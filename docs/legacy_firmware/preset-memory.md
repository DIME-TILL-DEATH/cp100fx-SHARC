# Preset bank in DSP SDRAM and accelerator placement — planning decision 2026-12-26

> Historical MONO firmware research, not a current implementation guide. Old research source paths, scripts, build commands and test results below describe the original investigation only; those files are not retained in dev. Maintained code and runnable tests: [effect-library](../../sharc-cces/effect-library/README.md). Current decisions: [library-decisions.md](library-decisions.md). Numerical estimates are not target measurements.

Owner requests fast preset changes from RAM directly attached to DSP and a bank of 100 slots, each able to contain A2 Full + a mono 8192-tap cabinet IR + 1 KiB of other data. Preserve 8192-tap cabinet support and evaluate IIR accelerator for parametric EQ and other stationary biquad cascades. This is a capacity/design plan, not a new allocation, protocol or implementation.

## Physical capacity and currently qualified memory

- DEV_BOARD PN_EB_V1A and STEREO PN_FXS_V3A schematics: MT48LC16M16 on MS0, 16M x16 = 256 Mbit = 32 MiB (33,554,432 bytes; 8,388,608 logical 32-bit words). See dev board/memory report (historical reference; not retained in dev: `blob/0d772f8e36e10186d453fc68922d76080e070ba9/docs/nam/production-memory.md`).
- MONO schematic PN_FX_V2B_Mod01 likewise D4D MT48LC16M16; see [MONO hardware](mono-hardware.md). Check installed component/grade and timing on each board. DEV_BOARD measured SDCLK100 MHz and only the 12,789-word destructive staging test passed, not all addresses, DMA or concurrent audio.
- Current dev LDF opens only 0x200000..0x2031FF (12,800 words = 51,200 bytes = 50 KiB) for cold staging. Current baked Release uses internal staging; its SDRAM reservation is not runtime occupancy. For conservative planning reserve the entire 50 KiB, leaving 33,503,232 physical bytes (31.9512 MiB) before new allocations. Not yet available through the production linker or qualified for use. A dedicated NO_INIT preset bank and separate effect-buffer regions require LDF, memory/address/alias/refresh checks, cold READY qualification and DMA tests.
- Internal Block2 free 5804 words (22.67 KiB) in measured baked MAP; estimated 18443 words (72.04 KiB) without baked fixture, or 31232 (122 KiB) with qualified external cold staging. See pinned MAP (historical reference; not retained in dev: `blob/0d772f8e36e10186d453fc68922d76080e070ba9/docs/nam/production-memory.md`). Keep hot NAM pools, active FIR/IIR coefficients, active histories required in SRAM, audio DMA and descriptors protected. Do not equate physical SRAM with remaining linker capacity or store 100 models internally.

## Canonical records

Use canonical N2P1 rather than NAM JSON or runtime packed SRAM pools. Current fixed Full shape: 12,146 float32 weights = 48,584 bytes; canonical N2P1 12,639 logical words = 50,556 bytes, includes layout/header and CRC. Current loader workspace 12,789 words includes 150 extra words of temporary records; these are shared, not part of each stored model. See pinned audio model report (historical reference; not retained in dev: `blob/0d772f8e36e10186d453fc68922d76080e070ba9/docs/nam/audio-isr.md`). One shared active model history and working area, not per preset. Other data budget 1024 bytes (packed 256 logical words), including proposed record metadata if it fits; format not fixed.

| Per-preset component | Bytes | KiB |
|---|---:|---:|
| N2P1 Full | 50556 | 49.3711 |
| Mono IR 8192 float32 | 32768 | 32 |
| Other data | 1024 | 1 |
| Full + IR + other | 84348 | 82.3711 |
| IR + other | 33792 | 33 |

All IRs stored as float32 for direct active-coefficient transfer, no 24-bit packing/decoding cost assumed. Compact raw weights save 1972 bytes/preset (197200 bytes for 100) but require reconstruction/validation of N2P1, so prefer canonical format. A compact weight-only Full + IR + other record is 82376 bytes. Amp_cab captures should skip the extra Cabinet by default, but an IR can still be stored with the preset. The cabinet payload is one 8192-tap mono convolution (not two independent 8192-tap channels).

Original MONO LDR [preset geometry](fir-ir-reconstruction.md) shows stride8192 float IR words and stride512 parameter words. A hypothetical 100 records of that geometry uses 3,481,600 bytes = 3.3203 MiB; user confirms old bank 100 presets with 8192-sample IRs. The original LDR analysis found initialized backing-region span for 99 strides, not independent proof of the complete legacy index/marker limits. New 1 KiB parameter record is user's budget, not the legacy 512-word (2 KiB) layout. Do not change shared legacy SPI protocol without separate coordinated change.

## Capacity with 100 presets

Let n be number of Full records, and 100-n IR-only. Payload bytes = 100*33792+n*50556. All 100 slots can be Full. No storage-based restriction on NAM slot count.

| Full + IR | IR only | Bank bytes | Bank MiB | Remaining MiB after 50 KiB staging and 3,609,920-byte effect allowance |
|---:|---:|---:|---:|---:|
| 0 | 100 | 3379200 | 3.2227 | 25.2858 |
| 25 | 75 | 4643100 | 4.4280 | 24.0805 |
| 50 | 50 | 5907000 | 5.6334 | 22.8751 |
| 75 | 25 | 7170900 | 6.8387 | 21.6698 |
| 100 | 0 | 8434800 | 8.0441 | 20.4644 |

100 Full records use 8434800 bytes (8.0441 MiB); remaining 25068432 bytes (23.9071 MiB) after staging, 21458512 bytes (20.4644 MiB) after the illustrative effects reserve. Max raw Full records floor(33554432/84348)=397; after staging still 397; after staging and effects reserve 354. These maxima ignore alignment, additional metadata and all other not-yet-recovered allocations and are not supported preset-count promises. Effect allowance from [compute budget](compute-budget.md) = 902480 float words (3.4427 MiB), deliberately charges all known large reference buffers/tables to SDRAM, even some that may ultimately be SRAM; not final allocator or tested memory consumption.

Recommended simple fixed-slot design: round max record to 4 KiB boundary = 86016 bytes (84 KiB, 21504 logical words). All 100 identical slots use 8,601,600 bytes (8.203125 MiB), with 1668 bytes padding per Full record. Can optionally use a larger slot to accommodate future formats; not a committed ABI. With 50 KiB staging and illustrative effects reserve, remaining 21291712 bytes (20.3054 MiB). Keep an indexed directory/type/length/version/checksum/validity metadata (within 1 KiB or budget separately), reserve separate validated address ranges, do not overlap live NAM pools, SDRAM staging, IRs, effect rings or DMA. Fixed slots mean even IR-only slots reserve Full capacity, which is fine for 100 presets; variable-sized storage optional but unnecessary for capacity.

## Fast switching plan

SDRAM is volatile: persistent source remains STM32-side storage (existing preset/IR data path, future canonical model transfer); populate and validate bank at startup and update changed slots, not read SD/flash or retransmit 84 KiB through SPI on every selection. Source of truth, transaction/CRC, READY/transport changes and fallback must be designed across both repositories. At switch request: check record type/size/version/CRC, use inactive staging and copy active IR into dedicated internal FIR buffers; quiesce NAM, load validated canonical image into existing SRAM pools, run folded preparation and required reset; only then activate coherent preset and fade in. Avoid mutating live state or FIR multi-iteration coefficients mid-flight. No assumption of dual active A2 Full, no CPU crossfade computing two Full instances, and no large clears or blocking SDRAM transfers in audio ISR. If NAM/IR unchanged, consider avoiding reload only after explicit state/bypass semantics verified. Load and validate ahead when possible; use DMA/foreground and state machine with bounded work, measure button-to-valid-audio latency and worst callback. Raw bus upper-bound illustration at SDCLK100MHz x16: 200 MB/s, 84,348 bytes ~0.422 ms ideally; not measured and excludes arbitration, row/refresh overhead, copies, packing, CRC and reset. Current baked startup performs 224x32 zero-sample prewarm (7168 samples, 149.33 ms nominal audio history at48k). This is separate from loading and must not be blindly repeated synchronously inside a callback; whether a faster correct initialization can replace it is open. RAM storage removes transfer bottleneck, not model initialization latency or time needed for safe switching.

## Cabinet emulator and IIR recommendation

- Retain 8192-tap mono cabinet as target with A2 Full. Offload direct FIR to FIRA with 32-frame pipeline, validate 4096 then8192 split/partial-sum alignment and concurrent NAM/SRAM contention. See [measured Full budget and FIRA estimate](compute-budget.md#cabinet-with-folded-full-dev-baseline). On DEV_BOARD current near-return peak230444/262144; added work budget for 10% margin <=5485 cycles/block minus untimed dispatcher. FIRA ideal arithmetic occupancy for 8192 is 50% at actual DEV_BOARD Fs, not measured throughput. Do not claim all accelerators or cabinet fit until measured; skip separate IR for captures that include cab unless explicitly requested.
- ADSP-21489 IIR accelerator is designed for biquad coefficient/state processing, separate MAC, 1440-word coefficient memory and DMA. [ADSP-21489 datasheet](https://www.analog.com/media/en/technical-documentation/data-sheets/ADSP-21483_21486_21487_21488_21489.pdf), [ADI 21489 IIR comparison](https://ez.analog.com/dsp/sharc-processors/f/q-a/61355/adsp-21489-iir-cycles/90032), [state handling](https://ez.analog.com/dsp/sharc-processors/a/documents/do25996/214xx-iir-accelerator---how-to-use-the-save-state-operation). Prioritize stationary/slowly changed cascades: parametric EQ (5 peaking + eligible HPF/LPF), Preamp tone sections, Master EQ/Presence. Compare optimized core SIMD with IIRA for B=32; group adjacent sections, preserve pre/post placement and per-channel state, convert coefficient sign/form and order, test impulse/frequency response, stability, precision and parameter transitions. Preserve IIR state across blocks, serialize coefficient changes; only save/reload state when needed. Single short filters or per-sample modulated/nonlinear paths may be better on core; do not assume acceleration free or move filter across NAM/Cab dependency. Separate IIRA timing/host service/resource from FIRA and CCLK; both share DMA and memory. Measure concurrently with Full and FIRA, including any pipeline stages, alignment and latency. Current compute table remains core baseline until measured offload cost; no claimed numerical/target verification of IIRA.
- Current scope: planning documents only, no LDF/driver/protocol changes, no device tests. Branch dev pinned 0d772f8e36e10186d453fc68922d76080e070ba9, legacy baseline 40c20ebcd4d6d501f295d2b708d5c2a88f77830d.

Stage7L Chorus update: conservative effects allowance is now 1037648 float words (3.9583 MiB), +2 shifted sine LUTs and both 2048-word rings. After100 fixed84KiB slots and50KiB staging, remaining 19.7897 MiB before unknown allocations. Original 100 Full+IR capacity conclusion unchanged. Earlier table above retains prior allowance for comparison; shared base LUT optimization pending verification.

Stage7M correction: BC6C2..BCEC1 is Detune's read-only sqrt window, not writable ring. 2048-word allocation unchanged, conservative total1037648 words unchanged; 100 Full slots still fit.

Stage7N Tremolo: original bipolar sine69002A adds65536 words; conservative reference allowance 1103184 float words (4.2083 MiB); after100 fixed84KiB slots +50KiB staging remaining 19.5397 MiB before unknown allocations. Optional shape LUT/double-buffer extra, shared transform optimization not yet qualified. 100 Full+IR slots still fit.
