#ifndef NAM_PROFILE_H
#define NAM_PROFILE_H

/* Single translation unit, debugger-only, before SPORT/DMA. */
#include "nam_pipeline_loader.h"
#include <stdint.h>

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

extern volatile unsigned long nam_profile_variant;
typedef struct {
	unsigned long min, avg, max, cycles[40];
} profile_stats_t;

volatile struct {
	int status;
	unsigned long blocks, mismatches, first_mismatch, invalid, changes;
	profile_stats_t baseline, x2;
} g_nam_profile;

static unsigned long baseline_words[1280];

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
	nam_profile_variant = variant;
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
			union { float value; uint32_t bits; } sample;
			unsigned long index = 32 * block + i;
			sample.value = profile_output[i];
			if ((sample.bits & 0x7f800000ul) == 0x7f800000ul || sample.value == 12345.0f)
				++g_nam_profile.invalid;
			if (!variant) {
				baseline_words[index] = sample.bits;
				if (index && baseline_words[index - 1] != sample.bits)
					++g_nam_profile.changes;
			} else if (baseline_words[index] != sample.bits) {
				if (!g_nam_profile.mismatches)
					g_nam_profile.first_mismatch = index;
				++g_nam_profile.mismatches;
			}
		}
		++g_nam_profile.blocks;
	}
	stats->avg = total / 40;
}

static void nam_profile_run(void)
{
	unsigned long dm *image = nam_pipeline_staging();
	int result;
	g_nam_profile.status = 1;
	if (!image) {
		g_nam_profile.status = -1;
		return;
	}
	profile_expand(image);
	result = nam_pipeline_load(image, NAM_N2P1_WORDS);
	if (result) {
		g_nam_profile.status = -10 - result;
		return;
	}
	g_nam_profile.status = 2;
	profile_pass(0, &g_nam_profile.baseline);
	g_nam_profile.status = 3;
	profile_pass(1, &g_nam_profile.x2);
	g_nam_profile.status = (g_nam_profile.invalid || !g_nam_profile.changes ||
		g_nam_profile.mismatches) ? -2 : 4;
}
#endif
