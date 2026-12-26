#ifndef CP100FX_DSP_FX_H
#define CP100FX_DSP_FX_H
#include "../dsp_chain.h"
#include "../../config.h"

/* Default build unchanged. Gate and compact PRE/POST slots are separate
 * target candidates. Extended profile is host qualification only. */
#ifndef CP100FX_FX_HOST_EXTENDED
#define CP100FX_FX_HOST_EXTENDED 0
#endif
#ifndef CP100FX_FX_GATE
#define CP100FX_FX_GATE CP100FX_FX_HOST_EXTENDED
#endif
#ifndef CP100FX_FX_SLOTS
#define CP100FX_FX_SLOTS CP100FX_FX_HOST_EXTENDED
#endif
#if CP100FX_FX_HOST_EXTENDED && (!CP100FX_FX_GATE || !CP100FX_FX_SLOTS)
#error Extended FX qualification requires gate and slots
#endif
#if CP100FX_FX_HOST_EXTENDED && (defined(__ADSP21000__) || defined(__ADSP21489__) || defined(__ECC__))
#error Extended FX requires a separate target memory and timing qualification
#endif

/* Nominal algorithm design rate. Board clock and measured ISR deadline
 * are independent; DEV_BOARD deliberately runs about 1.725% faster. */
#define CP100FX_FX_DESIGN_FS 48000u
#define CP100FX_FX_DESIGN_HALF_FS 24000u
/* Internal IDs ONLY, not STM32 SPI addresses. */
enum {
    CP100FX_DSP_MODULE_GATE=0x100u, CP100FX_DSP_MODULE_FX_PRE,
    CP100FX_DSP_MODULE_FX_POST, CP100FX_DSP_MODULE_SPATIAL,
    CP100FX_DSP_MODULE_PREAMP, CP100FX_DSP_MODULE_POWER_AMP,
    CP100FX_DSP_MODULE_PRESENCE, CP100FX_DSP_MODULE_CABINET,
    CP100FX_DSP_MODULE_MASTER_EQ, CP100FX_DSP_MODULE_TREMOLO,
    CP100FX_DSP_MODULE_OUTPUT
};
enum { CP100FX_FX_OFF=0u, CP100FX_FX_FADING=1u, CP100FX_FX_ACTIVE=2u,
       CP100FX_FX_FAULT=3u, CP100FX_FX_TAIL=4u };
enum { CP100FX_FX_CM=1u, CP100FX_FX_RF, CP100FX_FX_CH,
       CP100FX_FX_FL, CP100FX_FX_PH, CP100FX_FX_EQ };
enum { CP100FX_FX_SPACE_DL_ER=0u, CP100FX_FX_SPACE_RV=1u };
/* Single-word internal parameter requests. Slots retain separate parameter
 * banks per effect. Time and master-mid frequency use a single u16 request. */
#define CP100FX_FX_PARAM_TYPE 1u
#define CP100FX_FX_PARAM_WIRE(pos) (16u+(pos))
#define CP100FX_FX_SLOT_PARAM(kind,pos) (16u+32u*((kind)-1u)+(pos))
#define CP100FX_FX_PARAM_TIME_MS 128u
#define CP100FX_FX_PARAM_FREQUENCY_HZ 129u
#define CP100FX_FX_PARAM_TAILS 130u
#define CP100FX_FX_PARAM_IR_TOKEN 131u
#define CP100FX_FX_SPATIAL_DELAY(pos) (16u+(pos))
#define CP100FX_FX_SPATIAL_ER(pos) (32u+(pos))
#define CP100FX_FX_SPATIAL_RV(pos) (48u+(pos))
#define CP100FX_FX_SPATIAL_DELAY_ENABLE 64u
#define CP100FX_FX_SPATIAL_ER_ENABLE 65u

#if CP100FX_FX_GATE
extern const cp100fx_dsp_module_t cp100fx_dsp_gate;
void cp100fx_fx_gate_service(void);
unsigned cp100fx_fx_gate_status(void);
#endif
#if CP100FX_FX_SLOTS
extern const cp100fx_dsp_module_t cp100fx_dsp_fx_pre,cp100fx_dsp_fx_post;
void cp100fx_fx_slots_service(void);
unsigned cp100fx_fx_slots_status(unsigned id);
#endif
#if CP100FX_FX_HOST_EXTENDED
extern const cp100fx_dsp_module_t cp100fx_dsp_spatial;
extern const cp100fx_dsp_module_t cp100fx_dsp_preamp,cp100fx_dsp_power_amp;
extern const cp100fx_dsp_module_t cp100fx_dsp_presence,cp100fx_dsp_cabinet;
extern const cp100fx_dsp_module_t cp100fx_dsp_master_eq,cp100fx_dsp_tremolo,cp100fx_dsp_output;
void cp100fx_fx_extended_service(void);
void cp100fx_fx_spatial_service(void);
unsigned cp100fx_fx_extended_status(unsigned id);
unsigned cp100fx_fx_spatial_status(void);
/* Exclusive, stopped DMA only. Host causal FIR, not FIRA. Copies taps.
 * Call after chain init. No hidden unit impulse or active-bank replacement. */
int cp100fx_fx_cabinet_load(const float *taps,unsigned count);
/* Host only: prepare inactive IR, return nonzero token; no audio mutation.
 * Select token with IR_TOKEN in an atomic parameter bundle. */
unsigned cp100fx_fx_cabinet_stage(const float *taps,unsigned count);
#endif
/* Foreground polling; status is an ISR acknowledgement, not acceptance. */
unsigned cp100fx_fx_status(unsigned module);
#endif
