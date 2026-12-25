/* Host float32 model of the packed A/B/C schedules. Runs the real loader,
 * preparation and comparison code. No emulation of SHARC timing or ABI. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "../../source/nam/nam_a2_ref.h"

#define dm
#ifndef CP100FX_NAM_PROFILE
#define CP100FX_NAM_PROFILE 1 /* comparative host model */
#endif
static unsigned long ram[0xe8000];
#define NAM_DM_AT(a) (ram + (a))
#include "../../source/nam/pipeline/nam_pipeline_loader.c"
static unsigned long ticks;
#define __builtin_emuclk() (++ticks)
#define PROFILE_MODE1_READ() (0ul) /* host is not an ABI simulator */
#include "../../source/nam/pipeline/nam_profile.h"

volatile unsigned long nam_profile_variant_v2;
const float *NAM_IN;
float *NAM_OUT;
unsigned long NAM_N[2];

static float value(unsigned long bits)
{
	profile_word_t word;
	word.bits = bits;
	return word.value;
}

static unsigned long bits(float x)
{
	profile_word_t word;
	word.value = x;
	return word.bits;
}

void nam_reset_c(void)
{
	unsigned long *model = ram + MODEL;
	model[8] = model[6];
	memset(ram + model[6], 0, model[7] * sizeof(*ram));
	for (int l = 0; l < 24; ++l) {
		unsigned long *d = model + 11 + 24 * l;
		d[3] = d[0];
		memset(ram + d[0], 0, d[1] * sizeof(*ram));
	}
}

static float render(float input)
{
	unsigned long *model = ram + MODEL;
	float x[8], sums[8] = {0}, activation[8], head[2] = {0};
	for (int c = 0; c < 8; ++c)
		x[c] = input * value(ram[model[3] + c]);

	for (int l = 0; l < 23; ++l) {
		unsigned long *d = model + 11 + 24 * l;
		unsigned long *ring = ram + d[0], *w = ram + d[7];
		unsigned long pos = d[3] - d[0], row = 2 * (d[5] + 1);
		if (l == 0 && nam_profile_variant_v2 == 2) {
			assert(d[1] == 6 && d[5] == 6 && d[6] == 0xfffffffful);
			ring[pos] = bits(input);
			pos = (pos + 1) % 6;
		} else {
			assert(pos % 8 == 0);
			for (int c = 0; c < 8; ++c) ring[pos + c] = bits(x[c]);
			pos = (pos + (l && nam_profile_variant_v2 ? 8 : 6) + d[2]) % d[1];
		}
		d[3] = d[0] + pos;
		for (int c = 0; c < 8; ++c) {
			unsigned long *pre = d + 8 + 4 * (c / 2) + c % 2;
			unsigned long *coeff = w + row * (c / 2) + c % 2;
			float mix = value(l && nam_profile_variant_v2 && c >= 2 ? coeff[-2] : pre[0]);
			float y = value(pre[2]) + input * mix;
			for (unsigned long j = 0; j < d[5]; ++j)
				y += value(ring[(pos + j) % d[1]]) * value(coeff[2 * j]);
			activation[c] = fmaxf(y, y * 0.01f);
			sums[c] += activation[c];
		}
		if (l == 22) break;
		for (int c = 0; c < 8; ++c) {
			unsigned long *r = w + 4 * row + 18 * (c / 2) + c % 2;
			for (int j = 0; j < 8; ++j) x[c] += activation[j] * value(r[2 * j]);
			x[c] += value(r[16]);
		}
	}
	for (int j = 0; j < 8; ++j) ram[model[8] + j] = bits(sums[j]);
	model[8] = HEAD + (model[8] - HEAD + 8) % 128;
	for (int j = 0; j < 128; ++j)
		head[j % 2] += value(ram[HEAD + (model[8] - HEAD + j) % 128]) * value(ram[model[4] + j]);
	return (head[0] + head[1] + value(model[10])) * value(model[5]);
}

void nam_process_c(void)
{
	for (unsigned long i = 0; i < NAM_N[0]; ++i) NAM_OUT[i] = render(NAM_IN[i]);
}

/* Optional external comparison. Text hex words keep stdin portable. */
static unsigned long read_word(void)
{
	unsigned long word;
	assert(scanf("%lx", &word) == 1);
	return word;
}

static void compare(void)
{
	enum { N = 48000 };
	static float weights[12146], history[50960], input[N], output[4][N];
	nam_a2_state ref;
	unsigned long *image = nam_pipeline_staging();
	for (int i = 0; i < 12146; ++i) weights[i] = value(read_word());
	for (unsigned long i = 0; i < NAM_N2P1_WORDS; ++i) image[i] = read_word();
	for (int i = 0; i < N; ++i) input[i] = value(read_word());
	assert(nam_a2_ref_init(&ref, 8, weights, 12146, history, 50960) == 0);
	nam_a2_ref_process(&ref, input, output[3], N);
	for (int v = 0; v < 3; ++v) {
		assert(!nam_pipeline_load(image, NAM_N2P1_WORDS));
		if (v) nam_profile_prepare(v == 2);
		nam_profile_variant_v2 = v;
		nam_reset_c();
		for (int i = 0; i < N; ++i) output[v][i] = render(input[i]);
	}
	assert(!memcmp(output[0], output[1], sizeof(output[0])));
	for (int v = 1; v < 4; ++v) {
		const char *names[] = {"baseline", "scheduled", "folded", "reference"};
		double peak = 0, error = 0, energy = 0;
		for (int i = 0; i < N; ++i) {
			double base = output[0][i], diff = output[v][i] - base;
			assert(isfinite(diff));
			peak = fmax(peak, fabs(diff));
			error += diff * diff;
			energy += base * base;
		}
		printf("%s vs baseline: max_abs=%.9g rms=%.9g ESR=%.9g\n",
		       names[v], peak, sqrt(error / N), energy ? error / energy : NAN);
	}
}

/* Independent chronological Core-order oracle for generated target fixtures. */
static void reference_words(void)
{
	enum { N = 7168 };
	static float weights[12146], history[50960], input[N], output[N];
	nam_a2_state ref;
	for (int i = 0; i < 12146; ++i) weights[i] = value(read_word());
	for (int i = 0; i < N; ++i) input[i] = value(read_word());
	assert(nam_a2_ref_init(&ref, 8, weights, 12146, history, 50960) == 0);
	nam_a2_ref_process(&ref, input, output, N);
	for (int i = 0; i < N; ++i) {
		assert(isfinite(output[i]));
		printf("%08lx\n", bits(output[i]));
	}
}

int main(int argc, char **argv)
{
	if (argc == 2 && !strcmp(argv[1], "--reference-words")) {
		reference_words();
		return 0;
	}
	nam_pipeline_memory_init();
	nam_profile_run();
	#if CP100FX_NAM_TRAINED
	assert(g_nam_profile.version == 3 && g_nam_profile.status == 5);
	assert(g_nam_profile.blocks == 672 && g_nam_profile.samples == 7168);
	#else
	assert(g_nam_profile.version == 2 && g_nam_profile.status == 5);
	assert(g_nam_profile.blocks == 120 && g_nam_profile.baseline.changes == 1279);
	assert(!g_nam_profile.scheduled.mismatches && !g_nam_profile.folded.mismatches);
	#endif
	if (argc == 2 && !strcmp(argv[1], "--compare")) compare();
	return 0;
}
