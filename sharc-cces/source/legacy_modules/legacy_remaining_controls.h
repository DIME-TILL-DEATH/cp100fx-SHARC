#ifndef LEGACY_REMAINING_CONTROLS_H
#define LEGACY_REMAINING_CONTROLS_H

#include <math.h>
#include <stdint.h>

/* MONO LDR 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6.
 * Algebraic subset only; see docs/legacy_firmware/remaining-controls.md.
 * Valid unsigned UI values 0..127; EQ offsets are signed bytes.
 * No audio processing, state transitions or original libm equivalence.
 */
typedef struct { float dry, wet; } legacy_crossfade_t;
static inline float legacy_ctrl_n(uint8_t v) { return (float)v / 127.0f; }
static inline float legacy_ctrl_square(float x) { return x * x; }
static inline float legacy_ctrl_volume(uint8_t v) { return legacy_ctrl_square(legacy_ctrl_n(v)); }
static inline legacy_crossfade_t legacy_mod_mix(uint8_t v)
{
    legacy_crossfade_t g = { v <= 63u ? 1.0f : (127.0f-v)/64.0f,
                            v <= 63u ? (float)v/63.0f : 1.0f };
    return g;
}
static inline float legacy_flanger_step(uint8_t v) { return 0.0002f*legacy_ctrl_volume(v); }
static inline float legacy_flanger_width(uint8_t v) { return 1023.0f*legacy_ctrl_volume(v); }
static inline float legacy_flanger_feedback(uint8_t v) { return 0.9f*legacy_ctrl_n(v); }
static inline float legacy_mod_hpf_argument(uint8_t v) { return 20.0f+980.0f*legacy_ctrl_n(v); }
static inline float legacy_phaser_step(uint8_t v) { return 0.0001f*legacy_ctrl_volume(v); }
static inline float legacy_phaser_center(uint8_t v) { return 0.99f*powf((127.0f-v)/127.0f,0.1f); }
static inline float legacy_phaser_width(uint8_t v) { return legacy_ctrl_n(v); }
static inline float legacy_phaser_feedback(uint8_t v) { return 0.9f*sqrtf(legacy_ctrl_n(v)); }
static inline float legacy_eq_lpf_argument(uint8_t v) { return 1000.0f+19000.0f*legacy_ctrl_square((127.0f-v)/127.0f); }
/* band must be 0..4, and offset within the original GUI range. */
static inline int legacy_eq_frequency(unsigned band, int8_t offset)
{
    static const int base[5] = {120,360,800,2000,6000};
    static const int step[5] = {1,1,2,10,50};
    return base[band]+step[band]*(int)offset;
}
static inline float legacy_eq_q(int8_t offset)
{
    return offset <= 30 ? 0.7f+0.01f*(float)offset : 0.1f*((float)offset-20.0f);
}
static inline float legacy_reverb_wet(uint8_t v) { return 0.1f*(v > 63u ? 1.0f : legacy_ctrl_square((float)v/63.0f)); }
static inline float legacy_reverb_time_control(uint8_t v) { return sqrtf(legacy_ctrl_n(v)); }
static inline float legacy_reverb_diffusion(uint8_t v) { return 0.7f*((127.0f-v)/127.0f); }
static inline uint32_t legacy_reverb_predelay_control(uint8_t v) { return 129u*(uint32_t)v; }
static inline float legacy_early_wet(uint8_t v) { return v > 63u ? 1.0f : legacy_ctrl_square((float)v/63.0f); }
static inline float legacy_amp_master(uint8_t v) { return 0.23287685215473175f+3.0f*legacy_ctrl_volume(v); }
static inline float legacy_amp_level(uint8_t v) { return 0.2f+0.8f*legacy_ctrl_n(v); }
static inline float legacy_amp_master_compensation(uint8_t v) { return 0.3f+0.7f*legacy_ctrl_square((127.0f-v)/127.0f); }
static inline float legacy_preamp_gain(uint8_t v) { return 1.0f+5.0f*legacy_ctrl_n(v); }
static inline float legacy_gate_threshold_argument(uint8_t v) { return -(17.0f+70.0f*((127.0f-v)/127.0f)); }
static inline unsigned legacy_gate_attack_control(uint8_t v) { return 10u*v+1u; }
static inline unsigned legacy_gate_decay_control(uint8_t v) { return 10u*v+10u; }
static inline float legacy_comp_threshold_argument(uint8_t v) { return -(24.0f+36.0f*sqrtf(legacy_ctrl_n(v))); }
static inline float legacy_rf_step(uint8_t v) { return 0.000001f+0.0003f*legacy_ctrl_volume(v); }
static inline float legacy_rf_lpf_control(uint8_t v) { return 0.0005f+0.02f*legacy_ctrl_n(v); }
static inline float legacy_rf_hpf_control(uint8_t v) { return 0.02f+0.24f*legacy_ctrl_n(v); }
static inline float legacy_rf_resonance_control(uint8_t v) { return 0.1f+0.8f*legacy_ctrl_n(v); }
static inline float legacy_rf_threshold_control(uint8_t v) { return 0.1f+8.0f*legacy_ctrl_n(v); }
static inline float legacy_rf_volume_control(uint8_t v) { return 0.5f+2.0f*legacy_ctrl_n(v); }
static inline float legacy_rf_ext_control(uint8_t v) { return 0.5f*legacy_ctrl_n(v); }
#endif
