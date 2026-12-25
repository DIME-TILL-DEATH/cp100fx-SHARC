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

#include "nam_profile_image.h"

extern volatile unsigned long nam_profile_variant_v2;
typedef struct {
	unsigned long min, avg, max;
	unsigned long mismatches, first_mismatch, invalid, changes;
	float max_abs_error, esr;
	unsigned long cycles[40];
} profile_stats_t;

volatile struct {
	int status;
	unsigned long version, blocks;
	profile_stats_t baseline, scheduled, folded;
} g_nam_profile;

static profile_word_t baseline_words[1280];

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

static void profile_pass(unsigned long variant, volatile profile_stats_t *stats)
{
	unsigned long block, i, start, elapsed, total = 0;
	float error_energy = 0.0f, signal_energy = 0.0f;
	uint32_t previous = 0;
	nam_profile_variant_v2 = variant;
	nam_reset_c();
	stats->min = 0xfffffffful;
	stats->max = 0;
	for (block = 0; block < 40; ++block) {
		for (i = 0; i < 32; ++i) {
			profile_input[i] = ((int)(((block * 32 + i) * 37) & 255) - 128) / 512.0f;
			profile_output[i] = 12345.0f;
		}
		NAM_IN = profile_input;
		NAM_OUT = profile_output;
		NAM_N[0] = 32;
		start = __builtin_emuclk();
		nam_process_c();
		elapsed = __builtin_emuclk() - start;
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
	stats->avg = total / 40;
	if (signal_energy > 0.0f) stats->esr = error_energy / signal_energy;
}

static void nam_profile_run(void)
{
	unsigned long dm *image = nam_pipeline_staging();
	unsigned int variant;
	g_nam_profile.version = 2;
	g_nam_profile.status = 1;
	if (!image) {
		g_nam_profile.status = -1;
		return;
	}
	profile_expand(image);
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
	/* This synthetic input and the first layer are dyadic with short
	 * mantissas. Even the folded path should agree bit for bit here. */
	g_nam_profile.status = (g_nam_profile.scheduled.mismatches ||
		g_nam_profile.folded.mismatches) ? -3 : 5;
}
#endif
