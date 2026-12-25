#ifndef NAM_PROFILE_H
#define NAM_PROFILE_H

/* Single translation unit, debugger-only, before SPORT/DMA. */
#include "nam_pipeline_loader.h"

extern const float dm *NAM_IN;
extern float dm *NAM_OUT;
extern unsigned long NAM_N[2];
extern void nam_reset_c(void);
extern void nam_process_c(void);

#pragma align _LONG
static float dm profile_input[32];
#pragma align _LONG
static float dm profile_output[32];

volatile struct {
	int status;
	unsigned long dm *staging;
	unsigned long cycles[40];
	unsigned long min, avg, max;
	float samples[40 * 32];
} g_nam_profile;

static void nam_profile_run(void)
{
	unsigned long dm *image = nam_pipeline_staging();
	unsigned long block, i, start, elapsed, total = 0;
	int result;

	if (!image) {
		g_nam_profile.status = -1;
		return;
	}
	g_nam_profile.staging = image;
	g_nam_profile.status = 1;
	while (g_nam_profile.status == 1)
		; /* Debugger writes the complete N2P1 image, then sets status to 2. */
	if (g_nam_profile.status != 2) {
		g_nam_profile.status = -2;
		return;
	}
	result = nam_pipeline_load(image, NAM_N2P1_WORDS);
	if (result) {
		g_nam_profile.status = -10 - result;
		return;
	}

	nam_reset_c();
	g_nam_profile.min = 0xfffffffful;
	g_nam_profile.max = 0;
	for (block = 0; block < 40; ++block) {
		for (i = 0; i < 32; ++i)
			profile_input[i] = ((int)(((block * 32 + i) * 37) & 255) - 128) / 512.0f;
		NAM_IN = profile_input;
		NAM_OUT = profile_output;
		NAM_N[0] = 32;
		start = __builtin_emuclk();
		nam_process_c();
		elapsed = __builtin_emuclk() - start;
		g_nam_profile.cycles[block] = elapsed;
		total += elapsed;
		if (elapsed < g_nam_profile.min) g_nam_profile.min = elapsed;
		if (elapsed > g_nam_profile.max) g_nam_profile.max = elapsed;
		for (i = 0; i < 32; ++i)
			g_nam_profile.samples[32 * block + i] = profile_output[i];
	}
	g_nam_profile.avg = total / 40;
	g_nam_profile.status = 3;
}
#endif
