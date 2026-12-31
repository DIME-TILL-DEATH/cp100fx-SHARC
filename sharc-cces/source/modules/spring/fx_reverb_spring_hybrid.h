#ifndef FX_REVERB_SPRING_HYBRID_H
#define FX_REVERB_SPRING_HYBRID_H
#include "fx_spring_controls.h"
/* Proposed product categories; ECHO is a provisional fourth slot.
 * An unbound slot cannot be selected or enabled. */
enum {FX_SPRING_AMP,FX_SPRING_TANK,FX_SPRING_PEDAL,FX_SPRING_ECHO,FX_SPRING_TYPE_COUNT};
typedef struct {
    spring_low_state low;
    float history[SPRING_CORE_IR_MAX];
    fx_spring_ir ir_profiles[FX_SPRING_TYPE_COUNT];
    unsigned cursor;
    spring_core_sos dec[4],interp[4];
    unsigned raw[FX_SPRING_PARAMS],parity,released;
    float tone_state;
    fx_spring_controls live,target;
    fx_tail tail;
} fx_reverb_spring_hybrid;
void fx_reverb_spring_hybrid_init(fx_reverb_spring_hybrid *s);
void fx_reverb_spring_hybrid_reset(fx_reverb_spring_hybrid *s);
/* Idle only. Immutable caller-owned coefficients until the slot is replaced.
 * NULL,0 unbinds; enabling requires a populated selected slot. */
int fx_reverb_spring_hybrid_bind_ir(fx_reverb_spring_hybrid *s,unsigned type,const float *ir,unsigned n);
int fx_reverb_spring_hybrid_set(fx_reverb_spring_hybrid *s,unsigned parameter,unsigned value);
int fx_reverb_spring_hybrid_process(fx_reverb_spring_hybrid *s,fx_block b);
int fx_reverb_spring_hybrid_process_mono(fx_reverb_spring_hybrid *s,float *left,unsigned frames);
int fx_reverb_spring_hybrid_active(const fx_reverb_spring_hybrid *s);
#endif
