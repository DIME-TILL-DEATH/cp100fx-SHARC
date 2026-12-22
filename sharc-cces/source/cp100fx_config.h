#ifndef CP100FX_CONFIG_H
#define CP100FX_CONFIG_H

/*
 * Board and bring-up parameters for CP100FX Rev. 3A (ADSP-21489 + AK4621).
 *
 * Every value below is a *bring-up assumption*. Items marked VERIFY have not
 * been checked on hardware. Override any of them with -D in the project
 * settings instead of editing the platform sources.
 */

/*
 * Hardware/project variant selection.
 * Define exactly one of MONO_MODEL, STEREO_MODEL or DEV_BOARD in the
 * compiler preprocessor settings. If none is supplied, DEV_BOARD is used
 * for the current standalone hardware bring-up.
 *
 * The selector is intentionally only a configuration identity at this stage:
 * variant-specific SRU pin maps and peripheral behavior are not implemented
 * until the schematic differences are fully mapped.
 */
#if !defined(MONO_MODEL) && !defined(STEREO_MODEL) && !defined(DEV_BOARD)
#define DEV_BOARD 1
#endif

#if (defined(MONO_MODEL) + defined(STEREO_MODEL) + defined(DEV_BOARD)) != 1
#error "Define exactly one project type: MONO_MODEL, STEREO_MODEL or DEV_BOARD"
#endif

/* 24.576 MHz crystal on the Rev. 3A sheet. The audio clocks are derived from it. */
#define CP100FX_CLKIN_HZ 24576000u

/*
 * SYSTEM REQUIREMENT (project owner): audio sample rate 48 kHz, 24-bit.
 * With a 24.576 MHz MCLK that is MCLK = 512 fs (AK4621 normal speed,
 * DFS = 0). NOTE: STM32 CODEC_Start() writes reg 02h = 0x65 (DFS = double
 * speed, 256 fs), which would give 96 kHz with this MCLK and conflicts with
 * the 48 kHz requirement. The STM32 codec setup must be reconciled
 * (see Handoff.md). VERIFY with a scope on DAI_P09 (LRCK).
 */
#ifndef CP100FX_AUDIO_SAMPLE_RATE_HZ
#define CP100FX_AUDIO_SAMPLE_RATE_HZ 48000u
#endif
#define CP100FX_AUDIO_MCLK_RATIO 512u /* MCLK / fs, must match AK4621 CKS/DFS */
#define CP100FX_AUDIO_BICK_RATIO 64u  /* BICK / fs: two 32-bit I2S slots */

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
#define CP100FX_DRIVE_BICK 1 /* DAI_P05 -> AK4621 BICK  */
#endif
#ifndef CP100FX_DRIVE_LRCK
#define CP100FX_DRIVE_LRCK 1 /* DAI_P09 <-> AK4621 LRCK */
#endif

/*
 * PCG divisors are counted in PCG input-clock (CLKIN) cycles.
 * MCLK divisor 1 relies on the PCG passing CLKIN straight through. VERIFY
 * that 24.576 MHz appears on DAI_P08.
 */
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

/*
 * LRCK phase relative to BICK, in CLKIN cycles. Half a BICK period makes LRCK
 * change on the opposite BICK edge, as I2S requires. VERIFY the BICK/LRCK
 * relation with a scope; if audio is shifted by one bit, change this value.
 */
#ifndef CP100FX_PCG_LRCK_PHASE
#define CP100FX_PCG_LRCK_PHASE (CP100FX_PCG_BICK_DIV / 2u)
#endif

/* Frames (L+R pairs) per DMA half-buffer. 32 frames = 667 us at 48 kHz. */
#ifndef CP100FX_AUDIO_BLOCK_FRAMES
#define CP100FX_AUDIO_BLOCK_FRAMES 32u
#endif

/*
 * Set to 1 (project define -DCP100FX_STANDALONE_BRINGUP=1) to start audio
 * without waiting for the STM32 startup preset stream, e.g. on the bench with
 * only JTAG attached. The master volume starts at the value below (0..127)
 * instead of mute, so keep the analog output safe when enabling it.
 */
#ifndef CP100FX_STANDALONE_BRINGUP
#define CP100FX_STANDALONE_BRINGUP 1
#endif
#ifndef CP100FX_BRINGUP_MASTER_VOLUME
#define CP100FX_BRINGUP_MASTER_VOLUME 32u
#endif

/*
 * Width of the active-low ready pulse on DAI_P07 (STM32 PB9, falling edge),
 * as a busy-loop count (a few core cycles per iteration). VERIFY the pulse on
 * a logic analyser; make it longer if the STM32 misses it.
 */
#ifndef CP100FX_READY_PULSE_LOOPS
#define CP100FX_READY_PULSE_LOOPS 100u
#endif

/* Polls (~tens of microseconds) SSEL must stay low to be treated as a bulk transfer. */
#ifndef CP100FX_SSEL_SETTLE_POLLS
#define CP100FX_SSEL_SETTLE_POLLS 2000u
#endif

/*
 * A SPI pair that stalls with SSEL asserted for this many polls is reported
 * as an error (about 2 s). While SSEL is inactive the driver waits forever.
 */
#ifndef CP100FX_SPI_PAIR_TIMEOUT_POLLS
#define CP100FX_SPI_PAIR_TIMEOUT_POLLS 50000000u
#endif

#endif
