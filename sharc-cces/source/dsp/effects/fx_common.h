#ifndef CP100FX_FX_COMMON_H
#define CP100FX_FX_COMMON_H
#include "dsp_fx.h"
typedef struct {float l,r;} fx_pair;
typedef struct {
    volatile unsigned requested, published, consumed, status, staged_enable;
    unsigned active_enable, fade;
} fx_mailbox;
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
