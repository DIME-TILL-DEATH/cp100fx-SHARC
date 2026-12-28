#ifndef LEGACY_COMPRESSOR_H
#define LEGACY_COMPRESSOR_H

/* Research-only reconstructed MONO module. See docs/legacy_firmware.
 * No production inclusion; explicit caller-owned state. */
#include <stdint.h>
#include <math.h>


typedef struct { float envelope_db; } legacy_compressor_state;

typedef struct {
    float threshold_db,ratio_makeup,slope,attack,release,output_db,output_gain;
} legacy_compressor_controls;

/* 126C95..126CD5. Threshold and output are already converted dB arguments. */
float legacy_compressor_makeup(float threshold_db,float ratio_makeup,float output_db);

void legacy_compressor_reset(legacy_compressor_state *s);

/* 126D79..126DD5; coefficient selection and offset verified in LDR.
 * libm and float arithmetic replace legacy helper/40-bit register behavior. */
float legacy_compressor_sample(legacy_compressor_state *s,float x,
    float threshold_db,float slope,float attack,float release,float output_gain);

/* Call with initialized controls; all setters recalculate makeup in MONO. */
int legacy_compressor_set(legacy_compressor_controls *c,unsigned pos,uint8_t v);

/* Reference initialization from explicit wire preset, not a reconstruction
 * of all startup calls. No division by uninitialized ratio. */
int legacy_compressor_init(legacy_compressor_controls *c,const uint8_t wire[5]);

float legacy_compressor_process(legacy_compressor_state *s,const legacy_compressor_controls *c,float x,int enabled);

/* Compressor 126CE2/126D0D/126D31, input unsigned 0..127.
 * Position 4 named KNEE by CP100FX MCU produces a release coefficient.
 * Host expf is an algebraic substitute for the legacy exp helper.
 */
float legacy_comp_makeup_ratio(uint8_t v);

float legacy_comp_slope(uint8_t v);

float legacy_comp_attack_coeff(uint8_t v);

float legacy_comp_release_coeff(uint8_t v);

float legacy_comp_threshold_argument(uint8_t v);
#endif
