#ifndef CP100FX_FX_COMMON_H
#define CP100FX_FX_COMMON_H
#include "dsp_fx.h"
typedef struct {float l,r;} fx_pair;
/* Bounded linear ramp, sample-rate independent of board clock. */
typedef struct {float value,target,delta;unsigned left;} fx_ramp;
void fx_ramp_set(fx_ramp *r,float target,unsigned samples);
float fx_ramp_tick(fx_ramp *r);
typedef struct {
    volatile unsigned requested, published, consumed, status, staged_enable;
    unsigned active_enable, fade;
} fx_mailbox;
/* Internal foreground transaction inspection. Raw equals applied at
 * admission. Cancel restores raw/applied and cancels unconsumed publish
 * while the chain barrier is held. rollback repairs inactive resources. */
typedef struct {
    fx_mailbox *mb;
    volatile unsigned *raw;
    unsigned *applied;
    unsigned count;
    int (*validate)(unsigned module,unsigned parameter,unsigned value);
    void (*rollback)(unsigned module);
    int resource_ready;
} fx_control_view;
#if CP100FX_FX_GATE
int cp100fx_fx_gate_view(fx_control_view *v);
#endif
#if CP100FX_FX_SLOTS
int cp100fx_fx_slots_view(unsigned module,fx_control_view *v);
#endif
#if CP100FX_FX_HOST_EXTENDED
int cp100fx_fx_extended_view(unsigned module,fx_control_view *v);
int cp100fx_fx_spatial_view(fx_control_view *v);
#endif
typedef fx_pair (*fx_tick_fn)(void *context,fx_pair in);
void fx_mailbox_init(fx_mailbox *m);
int fx_request_enable(fx_mailbox *m,unsigned value);
int fx_can_publish(const fx_mailbox *m);
int fx_is_stopped(const fx_mailbox *m);
int fx_needs(const fx_mailbox *m);
void fx_publish(fx_mailbox *m);
int fx_pending(const fx_mailbox *m);
void fx_ack(fx_mailbox *m);
int fx_render(fx_mailbox *m,cp100fx_dsp_block_t *b,fx_tick_fn tick,void *context);
#endif
