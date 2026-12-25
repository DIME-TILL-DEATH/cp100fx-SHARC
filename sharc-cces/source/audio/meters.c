#include "../config.h"
#if DSP_SPI_CONTROL
#include "meters.h"

/* Peak magnitudes in Q1.23 units. The inputs have already been saturated. */
typedef struct { unsigned int l, r; } peaks_t;
static peaks_t window[METER_COUNT];
static volatile peaks_t published[METER_COUNT];
static volatile unsigned int generation;
static unsigned int blocks;

static unsigned int peak(unsigned int old, int v)
{
    unsigned int magnitude = v < 0 ? 0u - (unsigned int)v : (unsigned int)v;
    return magnitude > old ? magnitude : old;
}

void meters_process(const int *in_l, const int *in_r, const int *out_l,
        const int *out_r, unsigned int frames)
{
    unsigned int i;
    peaks_t input = window[METER_INPUT], output = window[METER_OUTPUT];
    for (i = 0; i < frames; ++i) {
        input.l = peak(input.l, in_l[i]);
        input.r = peak(input.r, in_r[i]);
        output.l = peak(output.l, out_l[i]);
        output.r = peak(output.r, out_r[i]);
    }
    window[METER_INPUT] = input;
    window[METER_OUTPUT] = output;
    if (++blocks < 64u) return;

    blocks = 0;
    ++generation;
    for (i = 0; i < METER_COUNT; ++i) {
        published[i] = window[i];
        window[i].l = window[i].r = 0;
    }
    ++generation;
}

int meters_snapshot(unsigned int point, meter_sample_t *sample)
{
    unsigned int before = generation;
    if (!before || (before & 1u) || point >= METER_COUNT) return 0;
    sample->left = published[point].l;
    sample->right = published[point].r;
    sample->epoch = before >> 1;
    return before == generation;
}
#endif
