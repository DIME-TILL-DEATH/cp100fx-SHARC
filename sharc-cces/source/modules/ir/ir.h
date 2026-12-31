#ifndef MODULE_IR_H
#define MODULE_IR_H
#include "../../config.h"
#include "../nam/pipeline/nam_profile_mode.h"
#include "../../dsp/dsp_chain.h"
#include "../../control/wire.h"

/* Runtime NAM + IR fit is to be checked in MAP. Baked NAM fixture uses
 * the same SRAM reserve and is intentionally excluded from this IR build. */
#define CP100FX_IR_AVAILABLE (!CP100FX_NAM_PROFILE && !CP100FX_NAM_AUDIO_TEST)
#if CP100FX_IR_AVAILABLE
enum { IR_OFF, IR_WARMING, IR_FADING_IN, IR_ACTIVE, IR_FADING_OUT, IR_FAULT };
#define IR_HISTORY (IR_TAPS + CP100FX_AUDIO_BLOCK_FRAMES - 1u)
enum { IR_FAULT_NONE, IR_FAULT_BLOCK_SIZE, IR_FAULT_DMA_DEADLINE,
       IR_FAULT_NONFINITE, IR_FAULT_DMA_SUBMIT };

typedef struct {
    float (*coefficients)[IR_TAPS];
    float *history;
    volatile float (*output)[CP100FX_AUDIO_BLOCK_FRAMES];
    volatile unsigned int ir_state, ir_jobs, ir_misses, ir_warm_remaining;
    volatile unsigned int ir_fault_reason, ir_fault_fira_status;
    volatile unsigned int enable_request, volume_request, pan_request;
    volatile unsigned int valid, active_bank, swap_request;
    volatile float bank_normalization[2];
    unsigned int bank_ticket[2];
    unsigned int stage_bank, stage_ticket, next_ticket, stage_count, stage_ready;
    float stage_energy;
    unsigned int accel; /* opaque accelerator generation handle */
    unsigned int cursor, inflight, out_index, mix, swap_fade_in;
    float gain_l, gain_r;
} cp100fx_ir_context_t;

extern const cp100fx_dsp_ops_t cp100fx_ir;
/* Source-independent foreground writer, shared by SPI and future RAM
 * callers. Begin returns a nonzero ownership ticket, or zero when busy.
 * Write exactly IR_TAPS floats in order (zero-pad shorter inputs).
 * Finish computes the bank's energy normalization; activate publishes
 * only a completed bank. Abort releases only the caller's staged bank.
 * No pointer to internal coefficients escapes; calls never run in ISR. */
unsigned int ir_stage_begin(cp100fx_ir_context_t *ctx);
int ir_stage_write(cp100fx_ir_context_t *ctx, unsigned int ticket, const float *samples, unsigned int count);
int ir_stage_finish(cp100fx_ir_context_t *ctx, unsigned int ticket);
int ir_stage_activate(cp100fx_ir_context_t *ctx, unsigned int ticket);
void ir_stage_abort(cp100fx_ir_context_t *ctx, unsigned int ticket);

/* -1 fault or superseded/unknown ticket, 0 pending, 1 installed.
 * A local RAM activation invalidates a previous SPI image identity. */
int ir_activation_status(cp100fx_ir_context_t *ctx, unsigned int ticket);
#endif
#endif
