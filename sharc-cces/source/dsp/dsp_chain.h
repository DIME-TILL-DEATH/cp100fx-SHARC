#ifndef CP100FX_DSP_CHAIN_H
#define CP100FX_DSP_CHAIN_H

#include <stddef.h>

/* Internal module IDs/parameters, NOT the legacy STM32 wire addresses. */
enum { CP100FX_DSP_MODULE_NAM = 2u, CP100FX_DSP_MODULE_IR = 3u, CP100FX_DSP_MODULE_GATE = 4u,
       CP100FX_DSP_MODULE_FX1 = 5u, CP100FX_DSP_MODULE_FX2 = 6u,
       CP100FX_DSP_MODULE_EQ1 = 7u, CP100FX_DSP_MODULE_EQ2 = 8u,
       CP100FX_DSP_MODULE_RV = 9u };
enum { CP100FX_DSP_PARAM_ENABLE = 0u,
       CP100FX_DSP_PARAM_MONITOR = 1u, CP100FX_DSP_PARAM_INPUT = 2u,
       CP100FX_DSP_PARAM_VOLUME = 3u, CP100FX_DSP_PARAM_PAN = 4u,
       CP100FX_DSP_PARAM_THRESHOLD = 5u, CP100FX_DSP_PARAM_ATTACK = 6u,
       CP100FX_DSP_PARAM_DECAY = 7u,
       /* Effect-local legacy positions: FX_BASE + position (0..31). */
       CP100FX_DSP_PARAM_FX_BASE = 16u,
       CP100FX_DSP_PARAM_FX_TIME_MS = 64u,
       CP100FX_DSP_PARAM_FX_FREQUENCY_HZ = 65u,
       CP100FX_DSP_PARAM_FX_TYPE = 66u, /* local algorithm variant, not DSP3 slot TYPE */
       CP100FX_DSP_PARAM_FX_TAILS = 67u };

/* Normalized stereo float32, nominal [-1,1), headroom allowed.
 * Distinct planar buffers, fixed capacity CP100FX_AUDIO_BLOCK_FRAMES.
 * Modules process in place, never retain block pointers or allocate memory. */
typedef struct {
    float *left, *right;
    unsigned int frames;
} cp100fx_dsp_block_t;

/* An algorithm supplies distinct operations/state for each channel shape.
 * MONO processes L only (right=NULL); MONO_STEREO consumes L and writes
 * both planes (IR). STEREO consumes and writes both. */
enum { CP100FX_DSP_MONO = 1u, CP100FX_DSP_STEREO = 2u,
       CP100FX_DSP_MONO_STEREO = 3u };

typedef struct {
    unsigned int type;
    unsigned int channels;
    size_t storage_size; /* C sizeof units, not wire octets */
    /* init/reset only with exclusive ownership, never in the audio ISR. */
    int (*init)(void *storage);
    int (*reset)(void *storage);
    int (*needs_process)(const void *storage);
    /* 1 changed samples, 0 unchanged, negative fault with block unchanged. */
    int (*process)(void *storage, cp100fx_dsp_block_t *block);
    /* Foreground publishes requests; no writes to live history or waits. */
    int (*set_parameter)(void *storage, unsigned int parameter, unsigned int value);
    /* Raw ADC sidechain: mono receives L and right=NULL. */
    void (*sidechain)(void *storage, const float *left, const float *right, unsigned int frames);
} cp100fx_dsp_ops_t;

typedef struct {
    unsigned int id;
    const cp100fx_dsp_ops_t *volatile ops;
    void *volatile ctx;
    unsigned int channels;   /* channel shape required by this position */
    unsigned int assignable; /* fixed modules cannot be replaced */
    volatile unsigned int transition; /* audio/foreground retirement handshake */
    int assignment_result; /* foreground only */
} cp100fx_dsp_module_t;

/* Fixed-resource owner exposes the actual typed instance to foreground
 * loaders, not a second singleton state. NULL for unavailable/empty or
 * retiring slot. Do not retain assignable context pointers across service. */
void *cp100fx_dsp_context(unsigned int module);
/* Internal ops type, zero if unbound; foreground only. */
unsigned int cp100fx_dsp_bound_type(unsigned int module);
/* CPU-only assignable FX: one serialized foreground transaction.
 * ops is immutable and must outlive the binding; NULL means detach.
 * Same ops is a no-op, preserving the instance. New instances start OFF.
 * If PENDING, poll assignment_status and let the normal ISR run.
 * Failed preflight leaves old instance untouched. No SPI IDs here. */
enum {
    CP100FX_ASSIGN_PENDING = 0, CP100FX_ASSIGN_OK = 1,
    CP100FX_ASSIGN_INVALID = -1, CP100FX_ASSIGN_BUSY = -2,
    CP100FX_ASSIGN_NO_MEMORY = -3, CP100FX_ASSIGN_INIT_FAILED = -4,
    CP100FX_ASSIGN_DISABLE_FAILED = -5
};
int cp100fx_dsp_assign(unsigned int module, const cp100fx_dsp_ops_t *ops);
int cp100fx_dsp_assignment_status(unsigned int module);
/* Called from serialized foreground control_service, never the ISR. */
void cp100fx_dsp_service(void);

void cp100fx_dsp_chain_init(void);
int cp100fx_dsp_set_parameter(unsigned int module, unsigned int parameter,
        unsigned int value);
void cp100fx_dsp_chain_process(const int *rx_left, const int *rx_right,
        int *tx_left, int *tx_right, unsigned int frames);

/* Single ISR writer. Counts channel samples clipped at final output;
 * NaN at final output is silenced and counted separately. */
extern volatile unsigned int cp100fx_dsp_output_clips;
extern volatile unsigned int cp100fx_dsp_output_invalid;
#endif
