#ifndef CP100FX_CONFIG_H
#define CP100FX_CONFIG_H

/*
 * Hardware/project variant selection.
 * Define exactly one of MONO_MODEL, STEREO_MODEL or DEV_BOARD in the
 * compiler preprocessor settings. If none is supplied, DEV_BOARD is used.
 *
 * DEV_BOARD: PN_EB_V1A. MONO_MODEL: PN_FX_V2B_Mod01.
 * STEREO_MODEL retains the legacy clock plan.
 */
#if !defined(MONO_MODEL) && !defined(STEREO_MODEL) && !defined(DEV_BOARD)
#define DEV_BOARD 1
#endif

#if (defined(MONO_MODEL) + defined(STEREO_MODEL) + defined(DEV_BOARD)) != 1
#error "Define exactly one project type: MONO_MODEL, STEREO_MODEL or DEV_BOARD"
#endif

#ifndef CP100FX_AUDIO_SAMPLE_RATE_HZ
#if defined(DEV_BOARD)
#define CP100FX_AUDIO_SAMPLE_RATE_HZ 48828u /* rounded; exact fs = 25 MHz / 512 */
#else
#define CP100FX_AUDIO_SAMPLE_RATE_HZ 48000u
#endif
#endif

#if defined(DEV_BOARD)
/* PN_EB_V1A uses a 25 MHz ADSP-21489 crystal. */
#define CP100FX_CLKIN_HZ 25000000u
#else
/* Existing production MONO/STEREO clock plan. */
#define CP100FX_CLKIN_HZ 24576000u
#endif

/*
 * Both board types use 512 MCLK cycles and 64 BICK cycles per audio frame.
 * DEV_BOARD's exact sample rate is 25 MHz / 512 = 48,828.125 Hz.
 * Production MONO/STEREO use 24.576 MHz / 512 = 48 kHz.
 */
#define CP100FX_AUDIO_MCLK_RATIO 512u
#define CP100FX_AUDIO_BICK_RATIO 64u

/*
 * Which pins the SHARC drives. The AK4621 takes MCLK and BICK as inputs and,
 * unless the STM32 puts it into master mode (it does not), LRCK as an input
 * as well, so the default is that the SHARC PCG drives all three.
 * Set CP100FX_DRIVE_LRCK to 0 only if the codec is proven to be LRCK master:
 * driving LRCK from both sides would be a bus conflict.
 */
#ifndef CP100FX_DRIVE_MCLK
#define CP100FX_DRIVE_MCLK 1 /* DAI_P08 -> AK4621 MCLKI */
#endif
#ifndef CP100FX_DRIVE_BICK
#if defined(DEV_BOARD)
#define CP100FX_DRIVE_BICK 1 /* DAI_P06 -> AK4621 BICK */
#else
#define CP100FX_DRIVE_BICK 1 /* DAI_P05 -> AK4621 BICK */
#endif
#endif
#ifndef CP100FX_DRIVE_LRCK
#define CP100FX_DRIVE_LRCK 1 /* DAI_P09 <-> AK4621 LRCK */
#endif

/*
 * PCG divisors are counted in PCG input-clock (CLKIN) cycles.
 * DEV_BOARD: 25 MHz / {1, 8, 512} gives MCLK=25 MHz, BICK=3.125 MHz,
 * LRCK=48.828125 kHz. Production MONO/STEREO retain 24.576 MHz / {1,8,512}.
 */
#if defined(DEV_BOARD)
#define CP100FX_PCG_MCLK_DIV 1u
#define CP100FX_PCG_BICK_DIV 8u
#define CP100FX_PCG_LRCK_DIV 512u
#else
#define CP100FX_PCG_MCLK_DIV \
	(CP100FX_CLKIN_HZ / (CP100FX_AUDIO_SAMPLE_RATE_HZ * CP100FX_AUDIO_MCLK_RATIO))
#define CP100FX_PCG_BICK_DIV \
	(CP100FX_CLKIN_HZ / (CP100FX_AUDIO_SAMPLE_RATE_HZ * CP100FX_AUDIO_BICK_RATIO))
#define CP100FX_PCG_LRCK_DIV \
	(CP100FX_CLKIN_HZ / CP100FX_AUDIO_SAMPLE_RATE_HZ)

#if (CP100FX_PCG_MCLK_DIV * CP100FX_AUDIO_SAMPLE_RATE_HZ * \
		CP100FX_AUDIO_MCLK_RATIO) != CP100FX_CLKIN_HZ
#error "CLKIN is not an integer multiple of the requested MCLK"
#endif
#if (CP100FX_PCG_BICK_DIV * CP100FX_AUDIO_SAMPLE_RATE_HZ * \
		CP100FX_AUDIO_BICK_RATIO) != CP100FX_CLKIN_HZ
#error "CLKIN is not an integer multiple of the requested BICK"
#endif
#endif

#if (CP100FX_PCG_MCLK_DIV * CP100FX_AUDIO_MCLK_RATIO) != CP100FX_PCG_LRCK_DIV
#error "MCLK and LRCK divisors do not produce the configured 512-fs clock ratio"
#endif
#if (CP100FX_PCG_BICK_DIV * CP100FX_AUDIO_BICK_RATIO) != CP100FX_PCG_LRCK_DIV
#error "BICK and LRCK divisors do not produce the configured 64-fs clock ratio"
#endif

/*
 * LRCK phase relative to BICK, in CLKIN cycles. Half a BICK period makes LRCK
 * change on the opposite BICK edge, as I2S requires. VERIFY the BICK/LRCK
 * relation with a scope; if audio is shifted by one bit, change this value.
 */
#ifndef CP100FX_PCG_LRCK_PHASE
#define CP100FX_PCG_LRCK_PHASE (CP100FX_PCG_BICK_DIV / 2u)
#endif

/* Temporary baked model listening mode; normally off. */
#ifndef CP100FX_NAM_AUDIO_TEST
#define CP100FX_NAM_AUDIO_TEST 0
#endif

/* Opt-in one-run DSP benchmark, no normal audio/SPI startup. */
#ifndef CP100FX_DSP_BENCH
#define CP100FX_DSP_BENCH 0
#endif

/* Host regression defaults to full coverage. Target TestBench may omit
 * reverb implementation to keep code space available for compact work. */
#ifndef CP100FX_DSP_BENCH_REVERB
#define CP100FX_DSP_BENCH_REVERB 1
#endif

/* Opt-in bounded-error Tremolo candidate. Production remains exact until
 * target timing and waveform qualification, never silently change hashes. */
#ifndef CP100FX_TREMOLO_FAST_SAW
#define CP100FX_TREMOLO_FAST_SAW 0
#endif

/* Same-run Sine candidate; default production stays exact. */
#ifndef CP100FX_TREMOLO_SINE_PROBE
#define CP100FX_TREMOLO_SINE_PROBE 0
#endif

/* Extra same-run Chorus triple-tap candidate rows. Never menu variants. */
#ifndef CP100FX_CHORUS_TRIPLE_PROBE
#define CP100FX_CHORUS_TRIPLE_PROBE 0
#endif

/* Whole-block EQ assembly candidate; never enabled in production yet. */
#ifndef CP100FX_EQ_ASM_PROBE
#define CP100FX_EQ_ASM_PROBE 0
#endif

/* Active compact timing profile can retire EQ comparisons; host full
 * regression retains the EQ and ASM model coverage. */
#ifndef CP100FX_DSP_BENCH_EQ
#define CP100FX_DSP_BENCH_EQ 1
#endif
#ifndef CP100FX_MOD_SHARED_PROBE
#define CP100FX_MOD_SHARED_PROBE 0
#endif
#ifndef CP100FX_TREMOLO_CONTROL_PROBE
#define CP100FX_TREMOLO_CONTROL_PROBE 0
#endif
#if CP100FX_TREMOLO_CONTROL_PROBE && (!CP100FX_TREMOLO_SINE_PROBE || !CP100FX_TREMOLO_FAST_SAW)
#error Control-rate probe requires the qualified waveform candidates
#endif

/* Stereo frames (L+R pairs) per DMA half-buffer. */
#ifndef CP100FX_AUDIO_BLOCK_FRAMES
#define CP100FX_AUDIO_BLOCK_FRAMES 32u
#endif

#endif
