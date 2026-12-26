#ifndef LEGACY_EARLY_REFLECTIONS_H
#define LEGACY_EARLY_REFLECTIONS_H

/* Research-only reconstructed MONO module. See docs/legacy_firmware.
 * No production inclusion; explicit caller-owned state. */
#include <stdint.h>
#include <math.h>
#include "legacy_time_common.h"

typedef struct { float ring[16384], ramp; unsigned cursor; uint16_t taps[30]; } legacy_er_state;

typedef struct { float a,b; } legacy_er_pair;

typedef struct {
    legacy_er_state dsp;
    legacy_time_fir fir_a,fir_b;
    legacy_time_mailbox io;
    unsigned mix;
    float wet;
    int enabled;
} legacy_er_port;

extern const uint16_t legacy_er_base_taps[30];

extern const uint8_t legacy_er_weights[2][15];

void legacy_er_set_scale(legacy_er_state *s,float scale);

void legacy_er_set_size(legacy_er_state *s,uint8_t v);

float legacy_er_read(const legacy_er_state *s,unsigned offset);

void legacy_er_write(legacy_er_state *s,unsigned offset,float x);

/* SW12764F..1278DF, mathematical order; parallel SHARC summation differs. */
legacy_er_pair legacy_er_core(legacy_er_state *s,float x);

/* SW12790D wrapper consumes one mono input, publishes two wet outputs. */
legacy_er_pair legacy_er_tick(legacy_er_state *s,float x,float wet,int enabled);

float legacy_early_wet(uint8_t v);

/* ID17 positions 0 Mix and 1 Size. Explicit valid-wire API. */
int legacy_er_port_set(legacy_er_port *p,unsigned pos,uint8_t v);

void legacy_er_port_capture(legacy_er_port *p,unsigned parity,legacy_rv_pair post_dl_dry,legacy_rv_pair delay_return);

/* 12AA6B..12AA9A: disabled ER skips the core and publishes zeros.
 * This intentionally freezes the ER ring and wet ramp while disabled. */
void legacy_er_port_foreground(legacy_er_port *p);

/* The ER ISR return has FIR64 only (no DL/RV first-order pair). */
legacy_rv_pair legacy_er_port_return48(legacy_er_port *p);

float legacy_er_port_dry(const legacy_er_port *p);

legacy_rv_pair legacy_er_port_mix(const legacy_er_port *p,legacy_rv_pair dry,legacy_rv_pair er_return);
#endif
