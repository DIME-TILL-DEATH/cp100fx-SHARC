#ifndef FX_REVERB_COMMON_H
#define FX_REVERB_COMMON_H
#include <stdint.h>
#include "legacy_time_common.h"
#define LEGACY_RV_PRE_WORDS 16384u
typedef struct { float ring[LEGACY_RV_PRE_WORDS]; unsigned cursor; } legacy_rv_pre_state;
float legacy_reverb_wet(uint8_t v);
float legacy_reverb_time_control(uint8_t v);
float legacy_reverb_diffusion(uint8_t v);
uint32_t legacy_reverb_predelay_control(uint8_t v);
/* Exact float32 ratios, index domain -128..140 (all legacy taps). */
extern const float reverb_k_table[269];
static inline float legacy_rv_k(int n) { return reverb_k_table[n+128]; }
float reverb_fir_tick(legacy_time_fir *s,float x);
/* Numerically equivalent candidate, not bit-exact (changed sum order). */
float reverb_fir_folded_tick(legacy_time_fir *s,float x);
legacy_rv_pair reverb_return_tick(legacy_time_return *s,legacy_rv_pair x);
unsigned legacy_rv_predelay_ticks(uint8_t v);
float legacy_rv_pre_tick(legacy_rv_pre_state *s,float x,unsigned delay,float size_gain,float input_fade);
float legacy_rv_n(unsigned v);
unsigned legacy_rvd_size_word(unsigned v);
float legacy_rvd_scale(unsigned size_word);
#endif
