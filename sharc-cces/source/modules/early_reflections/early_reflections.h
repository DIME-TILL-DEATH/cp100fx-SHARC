#ifndef CP100FX_EARLY_REFLECTIONS_H
#define CP100FX_EARLY_REFLECTIONS_H
#include "../fx_slot.h"
#include "er_kernel.h"
#include "fx_tail.h"

#define CP100FX_ER_RING_WORDS 16384u
#define CP100FX_ER_EXTERNAL_WORDS (2u*CP100FX_ER_RING_WORDS)
#define CP100FX_ER_NONE 2u
typedef struct {
    cp100fx_er_state dsp;
    legacy_time_fir fir[2];
    cp100fx_er_pair held;
    fx_tail tail;
    float wet,target_wet,target_dry;
    unsigned parity;
} cp100fx_er_voice_t;
typedef struct {
    unsigned mix,size,enabled,tails,voice,serial;
    float wet,dry;
} cp100fx_er_controls_t;
typedef struct {
    cp100fx_er_voice_t voice[2];
    float *rings; /* caller-owned aligned external storage, exclusive lifetime */
    volatile cp100fx_er_controls_t snapshots[2];
    volatile unsigned generation,applied,applied_serial,active,retiring,active_busy,initialized,fault;
} cp100fx_er_context_t;

/* Call with exclusive ownership BEFORE ops.init. Does not allocate.
 * The owner retains both rings until the module has retired. */
int cp100fx_er_bind(cp100fx_er_context_t *ctx,float *rings,unsigned words);
extern const cp100fx_dsp_ops_t cp100fx_early_reflections_stereo;
#endif
