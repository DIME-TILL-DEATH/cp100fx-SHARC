#ifndef SPRING_LAB_H
#define SPRING_LAB_H
/* Wet-only 24 kHz research kernel; independent of FX/CCES/FIRA. */
#define SPRING_LAB_IR_MAX 2048u
#define SPRING_LAB_SECTIONS 48u
#define SPRING_LAB_STRETCH 3u
#define SPRING_LAB_DELAY_MAX 768u
enum {SPRING_LAB_PARAMETRIC,SPRING_LAB_HYBRID};
typedef struct {float z1,z2;} spring_lab_sos;
typedef struct {
    float delay[SPRING_LAB_DELAY_MAX],ap[SPRING_LAB_SECTIONS*SPRING_LAB_STRETCH];
    spring_lab_sos loss[2];
    unsigned length,sections,stretch,cursor,phase;
    float a,feedback;
} spring_lab_path;
typedef struct {
    spring_lab_path low[2];
    spring_lab_sos dec[3],interp[3];
    union {spring_lab_path upper;float history[SPRING_LAB_IR_MAX];} extra;
    const float *ir; /* caller-owned immutable causal coefficients */
    unsigned mode,n,cursor,parity;
    float early_gain,tail_gain;
} spring_lab;
/* t60 is a nominal DC loop-gain setting, not a measured broadband RT60.
 * IR must already be tapered, aligned and level calibrated. */
int spring_lab_init(spring_lab *s,unsigned mode,const float *ir,unsigned n,float t60,float early_gain,float tail_gain);
float spring_lab_tick(spring_lab *s,float x);
#endif
