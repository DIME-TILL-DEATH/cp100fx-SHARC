#ifndef SPRING_TYPES_H
#define SPRING_TYPES_H
/* Wet-only 24 kHz Spring kernel; independent of FX/CCES/FIRA. */
#define SPRING_CORE_IR_MAX 2048u
#define SPRING_CORE_SECTIONS 48u
#define SPRING_CORE_STRETCH 3u
#define SPRING_CORE_DELAY_MAX 768u
typedef struct {float z1,z2;} spring_core_sos;
typedef struct {
    /* AP state is phase-major: ap[phase*sections+section]. */
    float delay[SPRING_CORE_DELAY_MAX],ap[SPRING_CORE_SECTIONS*SPRING_CORE_STRETCH];
    spring_core_sos loss[2];
    unsigned length,sections,stretch,cursor,phase;
    float a,feedback,target_feedback;
} spring_core_path;
typedef struct {
    spring_core_path low[2];
    spring_core_sos dec[3],interp[3];
    unsigned parity;
} spring_low_state;
#endif
