#ifndef LEGACY_OUTPUT_H
#define LEGACY_OUTPUT_H

/* Research-only reconstructed MONO module. See docs/legacy_firmware.
 * No production inclusion; explicit caller-owned state. */
#include <stdint.h>
#include <math.h>


/* 126693..1266E4; final limiter, not the complete output gain path. */
float legacy_output_clip(float x);
#endif
