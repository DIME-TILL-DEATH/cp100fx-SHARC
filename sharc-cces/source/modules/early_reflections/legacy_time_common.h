#ifndef LEGACY_TIME_COMMON_H
#define LEGACY_TIME_COMMON_H

/* Research-only reconstructed MONO module. See docs/legacy_firmware.
 * No production inclusion; explicit caller-owned state. */
#include "../common/fx_types.h"
#include <math.h>
#include "../common/legacy_dsp_utils.h"

/* Research-only ID7/ID8 adapters and 48 kHz return path. Caller owns state,
 * initialization, serialization and scheduling. No SPI, ISR or production
 * integration; A/B are logical channels, not a physical pin assignment. */
#define LEGACY_TIME_FIR_WORDS 64u

typedef struct { float a,b; } legacy_rv_pair;

typedef struct {float ring[64];unsigned cursor;} legacy_time_fir;

typedef struct {legacy_first_order_state hp,lp;legacy_time_fir fir;} legacy_time_return_channel;

typedef struct {legacy_time_return_channel a,b;legacy_first_order_coeff hp,lp;} legacy_time_return;


extern const float legacy_time_fir_coeff[LEGACY_TIME_FIR_WORDS];

/* SW12542A: replace oldest, advance, accumulate oldest-to-newest. */
float legacy_time_fir_tick(legacy_time_fir *s,float x);
/* Same-order dual-channel FIR, one coefficient traversal. */
legacy_rv_pair cp100fx_er_fir_pair(legacy_time_fir *l,legacy_time_fir *r,float x,float y);

float legacy_time_return_one(legacy_time_return_channel *s,const legacy_time_return *c,float x);

legacy_rv_pair legacy_time_return_tick(legacy_time_return *s,legacy_rv_pair published);

float legacy_time_lpf_argument(fx_u8 v);
float legacy_time_hpf_argument(fx_u8 v);
float legacy_rv_dry(unsigned v);

float legacy_rv_wet(unsigned v);
#endif
