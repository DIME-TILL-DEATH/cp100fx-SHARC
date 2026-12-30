#ifndef NAM_PROFILE_H
#define NAM_PROFILE_H

/* Single translation unit, debugger-only, before SPORT/DMA. */
#include "nam_pipeline_loader.h"
#include "nam_profile_layout.h"

extern const float dm *NAM_IN;
extern float dm *NAM_OUT;
extern unsigned long NAM_N[2];
extern void nam_reset_c(void);
extern void nam_process_c(void);

#pragma align _LONG
static float dm profile_input[32];
#pragma align _LONG
static float dm profile_output[32];

#include "nam_profile_mode.h"
#if CP100FX_NAM_TRAINED
#include "../fixtures/nam_trained_fixture.h" /* generated locally; not distributed */
#ifndef PROFILE_MODE1_READ
#include <sysreg.h>
#define PROFILE_MODE1_READ() ((unsigned long)sysreg_read(sysreg_MODE1))
#endif
#define PROFILE_BLOCKS 224u
#else
#include "nam_profile_image.h"
#define PROFILE_BLOCKS 40u
#endif
#define PROFILE_SAMPLES (32u * PROFILE_BLOCKS)

extern volatile unsigned long nam_profile_variant_v2;
typedef struct {
	unsigned long min, avg, max;
	unsigned long mismatches, first_mismatch, invalid, changes;
	float max_abs_error, esr;
	unsigned long cycles[PROFILE_BLOCKS];
#if CP100FX_NAM_TRAINED
	unsigned long reference_failures, baseline_failures, mode1_failures;
	unsigned long mode1_before, mode1_after;
	float reference_max_abs_error, reference_esr;
#endif
} profile_stats_t;

volatile struct {
	int status;
	unsigned long version, blocks;
#if CP100FX_NAM_TRAINED
	unsigned long image_crc, samples;
#endif
	profile_stats_t baseline, scheduled, folded;
} g_nam_profile;

#if CP100FX_NAM_TRAINED
#pragma section("nam_test_data", ZERO_INIT)
#endif
static profile_word_t baseline_words[PROFILE_SAMPLES];

#if CP100FX_NAM_TRAINED
/* Identical integer probe generator to prepare_trained.py. Exact dyadic float. */
static float trained_input(unsigned long index)
{
	uint32_t x = (uint32_t)index + 1u;
	if (index >= PROFILE_SAMPLES - 512u) return 0.0f;
	x ^= x << 13; x ^= x >> 17; x ^= x << 5;
	if (index < 512u) return index == 0 ? 0.5f : (index == 256 ? -0.5f : 0.0f);
	return ((int)(x & 65535u) - 32768) / (index < 4096u ? 131072.0f : 32768.0f);
}

static float profile_abs(float x) { return x < 0.0f ? -x : x; }
static int profile_close(float actual, float expected)
{
	return profile_abs(actual - expected) <= 1.0e-5f + 1.0e-4f * profile_abs(expected);
}
static void profile_mode_check(volatile profile_stats_t *stats, unsigned long before)
{
	stats->mode1_before = before;
	stats->mode1_after = PROFILE_MODE1_READ();
	if (before != stats->mode1_after) ++stats->mode1_failures;
}
#endif

#if !CP100FX_NAM_TRAINED

static unsigned long profile_weight(unsigned long i)
{
	return i % 7 < 4 ? 0x3c000000ul : 0xbc800000ul;
}

static void profile_expand(unsigned long dm *image)
{
	unsigned long i, j, row, pos = 9 + 568;
	for (i = 0; i < NAM_N2P1_WORDS; ++i)
		image[i] = 0;
	for (i = 0; i < sizeof(profile_metadata) / sizeof(profile_metadata[0]); ++i)
		image[profile_metadata[i].offset] = profile_metadata[i].word;
	for (i = 0; i < 23; ++i) {
		unsigned long pre = 9 + 11 + 24 * i + 8;
		for (j = pre; j < pre + 16; ++j)
			image[j] = profile_weight(j);
	}
	/* Rechannel and head, then four convolution rows and residuals.
	 * Leave each guard pair zero. Loader verifies the fixed CRC. */
	for (i = 0; i < 24; ++i) {
		unsigned long count = image[pos + 1];
		pos += 2;
		row = i ? 2 * image[9 + 11 + 24 * (i - 1) + 5] + 2 : 0;
		for (j = 0; j < count; ++j) {
			if (!i ? j < 136 : (j < 4 * row ? j % row < row - 2 : j < 4 * row + 72))
				image[pos + j] = profile_weight(pos + j);
		}
		pos += count;
	}
}

#else
static void profile_expand(unsigned long dm *image)
{
	unsigned long i;
	for (i = 0; i < NAM_N2P1_WORDS; ++i) image[i] = trained_image[i];
}
#endif

static void profile_pass(unsigned long variant, volatile profile_stats_t *stats)
{
	unsigned long block, i, start, elapsed, total = 0;
	float error_energy = 0.0f, signal_energy = 0.0f;
	uint32_t previous = 0;
#if CP100FX_NAM_TRAINED
	float reference_error = 0.0f, reference_energy = 0.0f;
	unsigned long mode_before = PROFILE_MODE1_READ();
#endif
	nam_profile_variant_v2 = variant;
	nam_reset_c();
#if CP100FX_NAM_TRAINED
	profile_mode_check(stats, mode_before);
#endif
	stats->min = 0xfffffffful;
	stats->max = 0;
	for (block = 0; block < PROFILE_BLOCKS; ++block) {
		for (i = 0; i < 32; ++i) {
			#if CP100FX_NAM_TRAINED
			profile_input[i] = trained_input(block * 32 + i);
			#else
			profile_input[i] = ((int)(((block * 32 + i) * 37) & 255) - 128) / 512.0f;
			#endif
			profile_output[i] = 12345.0f;
		}
		NAM_IN = profile_input;
		NAM_OUT = profile_output;
		NAM_N[0] = 32;
		#if CP100FX_NAM_TRAINED
		mode_before = PROFILE_MODE1_READ();
		#endif
		start = __builtin_emuclk();
		nam_process_c();
		elapsed = __builtin_emuclk() - start;
		#if CP100FX_NAM_TRAINED
		profile_mode_check(stats, mode_before);
		#endif
		stats->cycles[block] = elapsed;
		total += elapsed;
		if (elapsed < stats->min) stats->min = elapsed;
		if (elapsed > stats->max) stats->max = elapsed;
		for (i = 0; i < 32; ++i) {
			profile_word_t sample;
			unsigned long index = 32 * block + i;
			sample.value = profile_output[i];
			if ((sample.bits & 0x7f800000ul) == 0x7f800000ul || sample.value == 12345.0f) {
				++stats->invalid;
				continue;
			}
			#if CP100FX_NAM_TRAINED
			{
				profile_word_t expected;
				float diff;
				expected.bits = trained_reference[index];
				diff = sample.value - expected.value;
				reference_error += diff * diff;
				reference_energy += expected.value * expected.value;
				if (profile_abs(diff) > stats->reference_max_abs_error)
					stats->reference_max_abs_error = profile_abs(diff);
				if (!profile_close(sample.value, expected.value)) ++stats->reference_failures;
				if (variant && !profile_close(sample.value, baseline_words[index].value)) ++stats->baseline_failures;
			}
			#endif
			if (index && previous != sample.bits)
				++stats->changes;
			previous = sample.bits;
			if (!variant) {
				baseline_words[index] = sample;
			} else {
				float ref = baseline_words[index].value;
				float diff = sample.value - ref;
				signal_energy += ref * ref;
				error_energy += diff * diff;
				if (diff < 0.0f) diff = -diff;
				if (diff > stats->max_abs_error) stats->max_abs_error = diff;
				if (baseline_words[index].bits != sample.bits) {
					if (!stats->mismatches) stats->first_mismatch = index;
					++stats->mismatches;
				}
			}
		}
		++g_nam_profile.blocks;
	}
	stats->avg = total / PROFILE_BLOCKS;
#if CP100FX_NAM_TRAINED
	stats->reference_esr = reference_energy > 0.0f ? reference_error / reference_energy : -1.0f;
#endif
	if (signal_energy > 0.0f) stats->esr = error_energy / signal_energy;
}

static void nam_profile_run(void)
{
	unsigned long dm *image = nam_pipeline_staging();
	unsigned int variant;
	#if CP100FX_NAM_TRAINED
	g_nam_profile.version = 3;
	g_nam_profile.samples = PROFILE_SAMPLES;
#else
	g_nam_profile.version = 2;
#endif
	g_nam_profile.status = 1;
	if (!image) {
		g_nam_profile.status = -1;
		return;
	}
	profile_expand(image);
#if CP100FX_NAM_TRAINED
	g_nam_profile.image_crc = image[6];
#endif
	for (variant = 0; variant < 3; ++variant) {
		volatile profile_stats_t *stats = variant == 0 ? &g_nam_profile.baseline :
			(variant == 1 ? &g_nam_profile.scheduled : &g_nam_profile.folded);
		int result = nam_pipeline_load(image, NAM_N2P1_WORDS);
		if (result) {
			g_nam_profile.status = -10 - result;
			return;
		}
		g_nam_profile.status = 2 + variant;
		if (variant) nam_profile_prepare(variant == 2);
		profile_pass(variant, stats);
		if (stats->invalid || !stats->changes || !stats->min) {
			g_nam_profile.status = -2;
			return;
		}
	}
	#if CP100FX_NAM_TRAINED
	/* Scheduled must retain baseline rounding. Folded may differ in low bits. */
	if (g_nam_profile.scheduled.mismatches) { g_nam_profile.status = -3; return; }
	for (variant = 0; variant < 3; ++variant) {
		volatile profile_stats_t *stats = variant == 0 ? &g_nam_profile.baseline :
			(variant == 1 ? &g_nam_profile.scheduled : &g_nam_profile.folded);
		if (stats->reference_failures || stats->baseline_failures || stats->mode1_failures ||
			!(stats->reference_esr >= 0.0f && stats->reference_esr <= 1.0e-8f) ||
			(variant && !(stats->esr >= 0.0f && stats->esr <= 1.0e-8f))) {
			g_nam_profile.status = -4;
			return;
		}
	}
	g_nam_profile.status = 5;
	#else
	/* This synthetic input and the first layer are dyadic with short
	 * mantissas. Even the folded path should agree bit for bit here. */
	g_nam_profile.status = (g_nam_profile.scheduled.mismatches ||
		g_nam_profile.folded.mismatches) ? -3 : 5;
	#endif
}
#endif
