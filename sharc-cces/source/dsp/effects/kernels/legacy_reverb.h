#ifndef LEGACY_REVERB_H
#define LEGACY_REVERB_H

/* Research-only reconstructed MONO module. See docs/legacy_firmware.
 * No production inclusion; explicit caller-owned state. */
#include <stdint.h>
#include <math.h>
#include "legacy_time_common.h"

/* Research-only MONO types 1..6. Explicit controls; no outer bypass,
 * predelay, phase advance, mode reset or production integration. */
#define LEGACY_RV_RING 196608u

/* MONO type0, SW12AD26..12AF03 plus alternate branches12B08A..12B17E.
 * Explicit valid line lengths/gains; original control initialization and
 * outer predelay/wet/tail wrapper are not part of this reference. */
#define LEGACY_RVD_COMB_WORDS 28778u

#define LEGACY_RVD_AP_WORDS 9910u

#define LEGACY_RVD_WORDS (16u*LEGACY_RVD_COMB_WORDS+8u*LEGACY_RVD_AP_WORDS)

/* Verified independent outer windows; not the complete enable/tail wrapper.
 * PreDelay before either core. Caller supplies valid cursor and gains. */
#define LEGACY_RV_PRE_WORDS 16384u

typedef struct { float ring[LEGACY_RV_RING]; uint32_t cursor; } legacy_rv_state;

typedef struct { unsigned type, count, begin[15], end[15], last, l[19], r[19], shift[8], mod[2]; } legacy_rv_layout;

typedef struct { float time, diffusion, damp1, damp2, phase, width, spring[7]; } legacy_rv_controls;

typedef struct {
    float ring[LEGACY_RVD_WORDS], short_ring[256], history[16], phase;
    unsigned comb_pos[16], ap_pos[8], cursor;
} legacy_rvd_state;

typedef struct {
    unsigned comb_len[16], ap_len[8];
    float gain[16], damping, phase_step;
    int alternate;
} legacy_rvd_controls;

typedef struct { float ring[LEGACY_RV_PRE_WORDS]; unsigned cursor; } legacy_rv_pre_state;

/* B7911 and Reverb wire positions11/12 have no proven GUI meaning.
 * Keep raw switches explicit rather than relabeling these transitions. */
typedef struct { float input,tail,wet,wet_step; int latch; } legacy_rv_fades;

typedef struct {
    legacy_rv_pre_state pre;
    legacy_rvd_state def;
    legacy_rv_state common;
    legacy_rvd_controls dc;
    legacy_rv_controls cc;
    legacy_rv_layout layout;
    legacy_rv_fades fade;
    unsigned type,time_wire,delay;
    float size_gain,scale,phase_step,wet_gain;
} legacy_rv_runtime;

typedef struct {
    legacy_rv_runtime runtime;
    legacy_time_return ret;
    legacy_time_mailbox io;
    unsigned mix;
    int enabled,tail_off,override,flag11,flag12;
} legacy_rv_port;

float legacy_reverb_wet(uint8_t v);

float legacy_reverb_time_control(uint8_t v);

float legacy_reverb_diffusion(uint8_t v);

uint32_t legacy_reverb_predelay_control(uint8_t v);

float legacy_rv_k(int n);

void legacy_rv_spring_time(legacy_rv_controls *c,unsigned v);

/* Caller supplies valid type1..6 and size factor .3..6; type4 ignores size.
 * Tables are exact initialized MONO DM words, not U2 memory geometry. */
int legacy_rv_setup(legacy_rv_layout *p,unsigned type,float scale);

unsigned legacy_rv_index(const legacy_rv_state *s,unsigned off);

float legacy_rv_rd(const legacy_rv_state *s,unsigned off);

void legacy_rv_wr(legacy_rv_state *s,unsigned off,float a);

float legacy_rv_ap(legacy_rv_state *s,const legacy_rv_layout *p,unsigned i,float a,float g);

float legacy_rv_damp(legacy_rv_state *s,const legacy_rv_controls *c,unsigned i,float a);

float legacy_rv_modap(legacy_rv_state *s,const legacy_rv_layout *p,const legacy_rv_controls *c,unsigned i,float a);

float legacy_rv_inj(const legacy_rv_state *s,const legacy_rv_layout *p,unsigned i,int n);

float legacy_rv_sum(const legacy_rv_state *s,const unsigned *t,const int8_t *w,unsigned n);

/* Fixed-offset Spring accumulator network. Write precedes scaling. */
legacy_rv_pair legacy_rv_spring(legacy_rv_state *s,const legacy_rv_controls *c,float a);

/* Core does NOT advance cursor or phase (original mode windows do not).
 * Controls phase in [0,2], width nonnegative, finite valid coefficients. */
legacy_rv_pair legacy_rv_core(legacy_rv_state *s,const legacy_rv_layout *p,const legacy_rv_controls *c,float x);

void legacy_rv_advance(legacy_rv_state *s);

/* No mutation on invalid lengths. Other inputs must be finite, phase in
 * [0,1], phase_step nonnegative, cursor<256 and active positions in range. */
int legacy_rvd_valid(const legacy_rvd_controls *c);

float legacy_rvd_interpolate(const legacy_rvd_state *s,float off);

float legacy_rvd_bank(legacy_rvd_state *s,const legacy_rvd_controls *c,unsigned ch,float x);

legacy_rv_pair legacy_rvd_tick(legacy_rvd_state *s,const legacy_rvd_controls *c,float x);

unsigned legacy_rv_predelay_ticks(uint8_t v);

float legacy_rv_pre_tick(legacy_rv_pre_state *s,float x,unsigned delay,float size_gain,float input_fade);

/* Types1..6: call AFTER core, unlike Default's internal phase advance. */
void legacy_rv_post_tick(legacy_rv_state *s,legacy_rv_controls *c,float phase_step);

/* Caller must configure valid Size/Time and filter coefficients before first
 * foreground tick. Raw override/alternate/latch are explicit internal state. */
int legacy_rv_port_set(legacy_rv_port *p,unsigned pos,uint8_t v);

/* Reverb send follows ER mix. */
void legacy_rv_port_capture(legacy_rv_port *p,unsigned parity,legacy_rv_pair post_er,legacy_rv_pair delay_return);

void legacy_rv_port_foreground(legacy_rv_port *p);

legacy_rv_pair legacy_rv_port_return48(legacy_rv_port *p);

float legacy_rv_port_dry(const legacy_rv_port *p);

/* Default mode controls. Wire values 0..127. Nominal Fs=24000. */
float legacy_rv_n(unsigned v);

unsigned legacy_rvd_size_word(unsigned v);

float legacy_rvd_scale(unsigned size_word);

void legacy_rvd_lengths(legacy_rvd_controls *c,float scale);

float legacy_rvd_decay_seconds(unsigned v);

void legacy_rvd_gains(legacy_rvd_controls *c,unsigned v);

float legacy_rvd_damping(unsigned v);

int legacy_rv_fade_tick(legacy_rv_fades *s,int enabled,int tail_off,
    int override,int flag11,int flag12);

/* Mode setup clears both long allocations, not short delay/pre-delay or
 * other state. Caller has initialized controls and state. */
int legacy_rv_runtime_type(legacy_rv_runtime *r,unsigned type);

void legacy_rv_runtime_time(legacy_rv_runtime *r,unsigned v);

int legacy_rv_runtime_size(legacy_rv_runtime *r,unsigned v);

void legacy_rv_runtime_damping(legacy_rv_runtime *r,unsigned v);

void legacy_rv_runtime_detune(legacy_rv_runtime *r,unsigned v);

void legacy_rv_runtime_diffusion(legacy_rv_runtime *r,unsigned v);

/* Shared half-rate wet output. The original fade-clear helper 12AACE only
 * clears Default's main allocation, including when a common mode is active.
 * Preserve that observation, not an intentional product-level fix. */
legacy_rv_pair legacy_rv_runtime_tick(legacy_rv_runtime *r,float x,int enabled,int tail_off,
    int override,int flag11,int flag12);
#endif
