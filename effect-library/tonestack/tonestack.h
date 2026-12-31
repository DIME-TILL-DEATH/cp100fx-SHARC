#ifndef CP100FX_TONESTACK_H
#define CP100FX_TONESTACK_H
#include <stddef.h>

/* Research-only API. Caller serializes prepare/request/begin/process.
 * No packed wire types; controls are logical integers 0..20. */
typedef enum { TS_NONE, TS_LINEAR_PRE, TS_LINEAR_POST, TS_MARSHALL, TS_FENDER, TS_MARK } ts_mode;
typedef enum { TS_SOS, TS_TPT } ts_algorithm;
typedef enum { TS_ROUTE_NONE, TS_ROUTE_PRE, TS_ROUTE_POST } ts_route;
typedef struct { unsigned bass, middle, treble; } ts_knobs;
typedef struct { double b[3], a[3]; unsigned order; } ts_analog;
typedef struct { float b[3], a[2], g, kpg, norm; unsigned order; } ts_section;
typedef struct { ts_section s[3]; ts_mode mode; ts_algorithm algorithm; ts_route route; } ts_config;
typedef struct { double raw_peak, final_peak, lambda, rounded_peak; int section; } ts_design_info;
typedef struct { float z[3][2]; } ts_history;
typedef struct { ts_config active, pending; ts_history history; unsigned waiting, mix; } ts_instance;
typedef struct { float current, target, step; unsigned remaining; } ts_gain_state;

#define TS_RAMP_FRAMES 128u
/* Foreground: generate unguarded analog sections, q=s/1000. Equal/None -> 0
 * sections (return 1 with all zero orders). Return 0 on invalid input. */
int ts_sections(ts_mode mode, ts_knobs target, ts_knobs capture, double fs, ts_analog out[3]);
/* Foreground: spectral-factor regularizer; limit in dB, default candidate 17.9.
 * Returns 0 on failure; does not modify caller's sections on failure. */
int ts_regularize(ts_analog sections[3], double limit_db, double fs, ts_design_info *info);
int ts_design(ts_config *out, ts_mode mode, ts_algorithm algorithm, ts_knobs target,
              ts_knobs capture, double fs, double limit_db, ts_design_info *info);
/* Fixed configuration; caller resets history before first use. */
void ts_history_reset(ts_history *h);
void ts_process_fixed(const ts_config *c, ts_history *h, float *x, size_t frames);
/* One history, fade to dry before switching at the next block boundary.
 * Begin once per block, process once at the returned route. */
void ts_init(ts_instance *s);
void ts_request(ts_instance *s, const ts_config *prepared);
ts_route ts_begin_block(ts_instance *s);
void ts_process(ts_instance *s, float *x, size_t frames);
/* Independent input gain; law is a research parameter, not a final decision. */
int ts_gain_prepare(float *out, unsigned gain, unsigned capture, double db_per_unit, double limit_db);
void ts_gain_init(ts_gain_state *s);
void ts_gain_request(ts_gain_state *s, float multiplier);
void ts_gain_process(ts_gain_state *s, float *x, size_t frames);
#endif
