#ifndef LEGACY_TREMOLO_CONTROL_H
#define LEGACY_TREMOLO_CONTROL_H

/* Partial control-law reconstruction, not original source or a complete effect.
 * MONO LDR blob 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6.
 * Evidence: docs/legacy_firmware/tremolo-reconstruction.md.
 * Valid UI values: 0..127; TAP time: nonzero milliseconds.
 * libm substitutes for legacy math helpers; not bit-exact SHARC arithmetic.
 * This header is deliberately not included by the production build.
 */
#include <math.h>
#include <stdint.h>

typedef struct {
    float shaping;       /* DM 0xE4BE1 */
    float normalized;    /* DM 0xE4BF1 */
    float threshold;     /* DM 0xE4BF2 immediately after setter */
} legacy_tremolo_modulation;

static inline float legacy_tremolo_intensity(uint8_t value)
{
    /* SW 0x12D832..0x12D852; sqrt-helper identification inferred. */
    return sqrtf((float)value) * (1.5f / sqrtf(127.0f));
}

static inline float legacy_tremolo_rate_step(uint8_t value)
{
    /* SW 0x12D85C..0x12D889. Preserve scale-before-product ordering. */
    const float scale = 0.0003f / powf(127.0f, 2.0f);
    return powf((float)value, 2.0f) * scale + 0.000001f;
}

static inline float legacy_tremolo_time_step(uint16_t milliseconds)
{
    /* SW 0x12D8F5..0x12D909; original zero-time behavior not established. */
    return 0.02083333395421505f / (float)milliseconds;
}

static inline legacy_tremolo_modulation legacy_tremolo_lfo_mod(uint8_t value)
{
    /* SW 0x12D891..0x12D8D2. E4BF2 may change during waveform processing. */
    const float v = (float)value;
    const float scale = 20.0f / powf(127.0f, 8.0f);
    legacy_tremolo_modulation out;
    out.shaping = powf(127.0f - v, 8.0f) * scale + 0.0005f;
    out.normalized = v * 0.007874015718698502f;
    out.threshold = v * 0.006299212574958801f + 0.1f;
    return out;
}

#endif
