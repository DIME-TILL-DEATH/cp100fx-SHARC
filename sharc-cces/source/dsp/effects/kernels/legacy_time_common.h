#ifndef LEGACY_TIME_COMMON_H
#define LEGACY_TIME_COMMON_H

/* Research-only reconstructed MONO module. See docs/legacy_firmware.
 * No production inclusion; explicit caller-owned state. */
#include <stdint.h>
#include <math.h>
#include "legacy_dsp_utils.h"

/* Research-only ID7/ID8 adapters and 48 kHz return path. Caller owns state,
 * initialization, serialization and scheduling. No SPI, ISR or production
 * integration; A/B are logical channels, not a physical pin assignment. */
#define LEGACY_TIME_FIR_WORDS 64u

typedef struct { float a,b; } legacy_rv_pair;

typedef struct {float ring[64];unsigned cursor;} legacy_time_fir;

typedef struct {legacy_first_order_state hp,lp;legacy_time_fir fir;} legacy_time_return_channel;

typedef struct {legacy_time_return_channel a,b;legacy_first_order_coeff hp,lp;} legacy_time_return;

/* Explicit mailbox: foreground updates published samples only when actually
 * called. Every ISR frame filters held samples, not alternating zeros. */
typedef struct {legacy_rv_pair send,published;} legacy_time_mailbox;

extern const float legacy_time_fir_coeff[LEGACY_TIME_FIR_WORDS];

/* SW12542A: replace oldest, advance, accumulate oldest-to-newest. */
float legacy_time_fir_tick(legacy_time_fir *s,float x);

float legacy_time_return_one(legacy_time_return_channel *s,const legacy_time_return *c,float x);

legacy_rv_pair legacy_time_return_tick(legacy_time_return *s,legacy_rv_pair published);

void legacy_time_capture(legacy_time_mailbox *m,unsigned parity,legacy_rv_pair x);

/* ISR12641D..126432 / 1264B8..1264CF: both Delay return slots
 * are added to each branch, in A then B order (not a per-channel send). */
legacy_rv_pair legacy_time_send_sum(legacy_rv_pair dry,legacy_rv_pair delay_return);

/* B78D8 increments on the ER mix path when B78D7 is nonzero.
 * Caller owns reset, flag and exact ISR branch scheduling. */
float legacy_time_rv_ramp_tick(float ramp,int flag);

/* ISR126536..126558, explicit B78D8 ramp (tick above; transition owner external). */
legacy_rv_pair legacy_time_rv_mix(legacy_rv_pair post_er,legacy_rv_pair delay_return,
    legacy_rv_pair rv_return,float dry,float ramp);

/* Research-only half-rate runtime. See docs/legacy_firmware/time-runtime.md.
 * Float32 algebraic library substitutes; no IRQ/concurrency or 48k return path. */
float legacy_time_up(float x,float step);

float legacy_time_down(float x,float step);

/* Wire Tail: 0=On (keep tail), nonzero=Off. Clear only when input fade
 * crosses below zero, not when it lands exactly on zero. Original behavior. */
int legacy_time_normal_fade(float *input,float *tail,int enabled,int tail_off);

float legacy_rv_dry(unsigned v);

float legacy_rv_wet(unsigned v);
#endif
