# ADI reference research for CP100FX — 2026-12-31

## Evidence and comparisons

- [ADSP-2148x datasheet Rev I, p.3](https://www.analog.com/media/en/technical-documentation/data-sheets/adsp-21483_21486_21487_21488_21489.pdf): at 400 MHz, IIR 5 ns/biquad, FIR 1.25 ns/tap, normalized for two streams in multichannel SIMD. Thus 2 CCLK/channel-section-sample for IIR, 0.5 CCLK/channel-tap for FIR; division 7.5 ns, reciprocal sqrt 11.25 ns. Core algorithm throughput, not complete callback. 5-section stereo IIR at 32 frames = 640 CCLK (0.244% DSP), excludes HP/LP etc.
- [ADI EngineerZone ADSP-21489 IIR cycles](https://ez.analog.com/dsp/sharc-processors/f/q-a/61355/adsp-21489-iir-cycles): staff confirms benchmark handwritten core ASM, not IIRA. User measured runtime biquad 10310 cycles for 512 samples / 3 sections (6.71 cycles/sample/section). This is third-party VDSP measurement, not CCES 2.12.1 or 32-frame test. ADI points to [ADSP-21364 multi-channel IIR/FIR broadcast/multi-coeff and divide examples](https://www.analog.com/en/products/adsp-21364.html), adaptable, not directly imported or benchmarked.
- [CCES SHARC library manual](https://www.analog.com/media/en/dsp-documentation/software-manuals/cces-sharclibrary-manual.pdf), pp 3-188 to 3-192: vector biquad DF2 coefficients a2,a1,b2,b1,b0 with signed feedback, PM coefficients and DM states; scalar API order differs. biquad_trans has a different layout, paired sections and numerical topology. Do not silently substitute state layouts or arithmetic. Pass 6 includes an isolated C/library/ASM comparison at 32 frames, not a replacement of full EQ.
- Our Pass 5 stereo EQ ASM dense 4339 CCLK (1.655%), vs C 5889 (2.246%), all 24 hashes match. Eight scheduled instructions per stereo pair per biquad = 4 nominal instructions/channel-section-sample, not measured standalone cycles. Full 4339/(32*5*2)=13.56 cycles including HP/LP and lifecycle. Halving just the biquad body could save 640 CCLK = 0.244 percentage points before stalls. Owner does not want chasing marginal improvements. Keep C mono 3264 (1.245%), measure direct-staging variant 2 and stop near target. Master C mono .864%, ASM stereo 1.276%.
- [CCES compiler manual](https://www.analog.com/media/en/dsp-documentation/software-manuals/cces-SharcCompiler-manual.pdf), pp 2-149/150: frecipsf generates RECIPS; frsqrtsf generates RSQRTS; fscalbf, conv_fix_by/conv_trunc_by, fclipf, favgf etc map to native instructions. Use exact constraints and explicit numerical gates, not global fast-math.

## Per-effect paths

| Effect | ADI reference / mechanism | Project action |
|---|---|---|
| EQ / Master EQ | SIMD IIR broadcast coefficient ASM and vector biquad | Already measured, finish direct staging comparison; no IIRA reservation for lightweight filters. |
| Chorus | SAM variable_delay, hardware circular DAG, shared oscillator | Current new triple block hoists invariant mode, shared delay base, inline compact LUT. Future fractional tap SIMD only in complete block; avoid isolated microbench trap. |
| Flanger | SAM effect_stereo_flanger / variable_delay | Same interpolation, independent channel states; paired L/R taps with aligned interleaved SRAM, preserve modulation/feedback. |
| Phaser | SAM allpass and biquad elements, multichannel IIR ASM | Fuse complete cascade, coefficient modulation not fixed block IIR; preserve feedback and per-sample phase. |
| Tremolo | SAM amplitude_modulation tutorial, shared oscillator and channel gain; compiler RECIPS | New Sine reciprocal candidate. Existing Saw polynomial passes sampled target gate. Linked mode already reuses wave, preserve independent smoothing and phase. Next block-specialize waveform if worthwhile. |
| Resonance Filter | SAM dynamically controlled biquad / auto-wah | Split control preparation from audio where possible; preserve random sequence, exact cutoff trajectories and state. No arbitrary decimation of modulation. |
| Compressor | SAM multiband compressor and SigmaStudio SHARC dynamics | Detector and gain computer benchmark separately; optimize log/exp approximation only after full-scale error, attack/release and gain curve tests. |
| Gate | Envelope and clickless gain | Already ~0.8% CPU; leave until other priorities. |
| Early Reflections | EE-295 block-based FIR delay taps, ADI SIMD FIR example | FIRA64 wet pipeline, no FIR in feedback, SRAM DMA windows and tail alignment. |
| Delay | EE-295 block-based delay and EE-286 SDRAM throughput | Profile read/writes separately; sequential tap windows staged via DMA, feedback causal distance and wrap/crossfade safeguards. |
| Classic/Spatial/Nonlinear | SAM Freeverb allpass/comb structure, EE-295/286 | Keep external SDRAM long lines, use short contiguous SRAM windows and independent feedback networks; move FIR64 outside feedback to FIRA. Measure actual memory costs before ASM rewrite. |
| Legacy Spring | Historical diagnostic | No optimization. |
| Parametric Spring | Already accepted optimized multirate scalar | Reference only; no rewrite. |
| Hybrid Spring | ADI accelerator pipelining | Offload feedforward FIR, align low path and wet latency; reference kernel unchanged. |
| IR | ADI FIR accelerator | Existing 4096-tap FIRA; shared sequential scheduling with Hybrid/FIR64 needs real NAM/SPORT qualification. |
| NAM | SIMD/dual memory fetch principles | Existing optimized A2-Full; no new change. |
| Preamp / Power Amp | SAM tube distortion polynomial, oversampling | Classic-only; excluded from optimization. |
| Pitch/ADT (separate branch) | variable delay and windowed heads | Research pointer only; no changes to separate branch. |

Sources: [ADI SHARC Audio Module audio elements](https://wiki.analog.com/resources/tools-software/sharc-audio-module/baremetal/audio-elements), [Tremolo tutorial](https://wiki.analog.com/resources/tools-software/sharc-audio-module/baremetal/tremelo-effect-tutorial), [SigmaStudio for SHARC](https://www.analog.com/en/resources/evaluation-hardware-and-software/software/sh_sigst_00.html). SAM examples use newer SHARC+/DDR and are algorithm references, not 21489 cycle estimates or drop-in APIs. SigmaStudio prebuilt algorithms are not automatically accessible as standalone royalty-free C source; do not copy unknown-license code.

## High-return spatial research

[EE-295 Implementing Delay Lines](https://www.analog.com/media/en/technical-documentation/application-notes/EE_295_SHARC_Rev_1.pdf) demonstrates sample feedback delay versus block DMA tap gathering. Older parallel-port hardware differs; preserve causal feedback dependencies and do not DMA across a read-after-write inside the block. [EE-286 Interfacing SDRAM Rev5 p.19](https://www.analog.com/media/en/technical-documentation/application-notes/ee286_rev5.pdf) explicitly includes 2148x and recommends sequential uninterrupted reads, matching read optimization modifier, stride 2 for SIMD reads, avoiding frequent row changes and DMA arbitration interruption. Current sdram.c writes SDRRC refresh configuration; no SDROPT/SDMODIFY setup visible. Do not globally change qualified SDRAM timing blindly: dedicated isolated SRAM vs SDRAM sequential/random/strided and DMA test first, then qualify full 32 MiB and real audio/NAM/FIRA contention. Split long rings into contiguous tap windows, preserve independent tails and external leases; short delays may require scalar causal path.

[ADI Analog Dialogue accelerator usage models](https://www.analog.com/en/resources/analog-dialogue/articles/leveraging-the-on-chip-fir-and-iir-hardware-accelerators.html): pipelining previous-frame outputs is a useful architecture, measured examples are ADSP-2156x and longer blocks, not comparable performance to 21489. Our isolated FIRA IR4096+Hybrid1536 peak 47.739% period, not CPU utilization, actual live schedule unqualified. Keep generic manager and exclusive production FIR reservation; no IIRA claim or simultaneous hardware assumption. Historical reference peaks Parametric Spring 4.28/4.35% M/S and Hybrid FIR1536 CPU 22.58/22.66% M/S; no new reverb target measurement. No optimization of accepted Spring math.

Priority: finish practical EQ, Chorus/Tremolo, then other modulation; high-return spatial study is likely more valuable than another ~0.2 DSP percentage point in EQ. All new timing candidates require actual CCES and board qualification.
