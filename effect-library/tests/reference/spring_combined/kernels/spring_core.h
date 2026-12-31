#ifndef SPRING_CORE_H
#define SPRING_CORE_H
/* Wet-only 24 kHz Spring kernel; independent of FX/CCES/FIRA. */
#define SPRING_CORE_IR_MAX 2048u
#define SPRING_CORE_SECTIONS 48u
#define SPRING_CORE_STRETCH 3u
#define SPRING_CORE_DELAY_MAX 768u
enum {SPRING_CORE_PARAMETRIC,SPRING_CORE_HYBRID};
typedef struct {float z1,z2;} spring_core_sos;
typedef struct {
    float delay[SPRING_CORE_DELAY_MAX],ap[SPRING_CORE_SECTIONS*SPRING_CORE_STRETCH];
    spring_core_sos loss[2];
    unsigned length,sections,stretch,cursor,phase;
    float a,feedback,target_feedback;
} spring_core_path;
typedef struct {
    spring_core_path low[2];
    spring_core_sos dec[3],interp[3];
    union {spring_core_path upper;float history[SPRING_CORE_IR_MAX];} extra;
    const float *ir; /* caller-owned immutable causal coefficients */
    unsigned mode,n,cursor,parity;
    float early_gain,tail_gain;
} spring_core;
/* t60 is a nominal DC loop-gain setting, not a measured broadband RT60.
 * IR must already be tapered, aligned and level calibrated. */
int spring_core_init(spring_core *s,unsigned mode,const float *ir,unsigned n,float t60,float early_gain,float tail_gain);
/* Serialized control update; no libm in tick. */
int spring_core_set_decay(spring_core *s,float t60);
float spring_core_tick(spring_core *s,float x);
#endif
