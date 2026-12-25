#ifndef LEGACY_DELAY_CONTROL_H
#define LEGACY_DELAY_CONTROL_H

#include <stdint.h>

/* Algebraic control reference for MONO LDR 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6.
 * See docs/legacy_firmware/delay-reconstruction.md. Valid UI inputs: 0..127.
 * Not a full effect, not bit-exact to legacy pow/div helpers, not in production.
 */
typedef struct {
    float a;
    float b;
} legacy_delay_pan_t;

static inline float legacy_delay_square(float x)
{
    return x * x;
}

static inline float legacy_delay_wet1(uint8_t v)
{
    return v > 63u ? 1.0f : legacy_delay_square((float)v / 63.0f);
}

static inline float legacy_delay_feedback(uint8_t v)
{
    return (float)v * 0.007874015718698502f;
}

static inline float legacy_delay_wet2(uint8_t v)
{
    return legacy_delay_feedback(v);
}

static inline legacy_delay_pan_t legacy_delay_pan(uint8_t v)
{
    const float k = 0.01587301678955555f;
    legacy_delay_pan_t p = {
        v >= 63u ? 1.0f : (float)v * k,
        v <= 63u ? 1.0f : (float)(127u - v) * k
    };
    return p;
}

/* Nominal frequency arguments to the legacy coefficient helpers, not measured
 * cutoff frequencies. Zero bypasses the associated filter in the DSP path.
 */
static inline float legacy_delay_lpf_argument(uint8_t v)
{
    return 1000.0f + 19000.0f * legacy_delay_square((float)(127u - v) / 127.0f);
}

static inline float legacy_delay_hpf_argument(uint8_t v)
{
    return 20.0f + 980.0f * legacy_delay_square((float)v / 127.0f);
}

static inline float legacy_delay_modulation_amount(uint8_t v)
{
    return 510.0f * legacy_delay_square((float)v / 127.0f);
}

static inline float legacy_delay_modulation_step(uint8_t v)
{
    return 0.00001f + 0.0002f * legacy_delay_square((float)v / 127.0f);
}

/* Time after both wire bytes have arrived (high byte first). No clamping;
 * intended MCU range 1..2730 ms. One foreground delay tick per two 48k frames.
 */
static inline uint32_t legacy_delay_time_ticks(uint16_t ms)
{
    return 24u * (uint32_t)ms;
}

static inline uint32_t legacy_delay_tap_reload(uint16_t ms)
{
    return 2u * legacy_delay_time_ticks(ms);
}

#endif
