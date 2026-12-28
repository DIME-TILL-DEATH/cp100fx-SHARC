#ifndef AUDIO_METERS_H
#define AUDIO_METERS_H

/* Single writer (audio ISR). Read without clearing from foreground. */
enum { METER_INPUT, METER_OUTPUT, METER_COUNT };
typedef struct {
    unsigned int epoch, left, right;
} meter_sample_t;

void meters_process(const int *in_l, const int *in_r, const int *out_l,
        const int *out_r, unsigned int frames);
int meters_snapshot(unsigned int point, meter_sample_t *sample);
#endif
