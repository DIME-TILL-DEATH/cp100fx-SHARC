#ifndef CP100FX_FX_TYPES_H
#define CP100FX_FX_TYPES_H

#include <stdint.h>

/* Logical control values, not packed memory. ADSP-21489 is word
 * addressed and has no exact uint8_t/uint16_t types. Keep host layout
 * where available; force word-sized types in the portability regression. */
#if defined(UINT8_MAX) && defined(UINT16_MAX) && !defined(FX_WORD_ADDRESS)
typedef uint8_t fx_u8;
typedef int8_t fx_i8;
typedef uint16_t fx_u16;
#else
typedef unsigned int fx_u8;
typedef int fx_i8;
typedef unsigned int fx_u16;
#endif

#endif
