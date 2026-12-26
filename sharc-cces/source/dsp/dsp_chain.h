#ifndef CP100FX_DSP_CHAIN_H
#define CP100FX_DSP_CHAIN_H

/* Internal module IDs/parameters, NOT the legacy STM32 wire addresses. */
enum { CP100FX_DSP_MODULE_NAM = 2u };
enum { CP100FX_DSP_PARAM_ENABLE = 0u,
       CP100FX_DSP_PARAM_MONITOR = 1u, CP100FX_DSP_PARAM_INPUT = 2u };

/* Normalized stereo float32, nominal [-1,1), headroom allowed.
 * Distinct planar buffers, fixed capacity CP100FX_AUDIO_BLOCK_FRAMES.
 * Modules process in place, never retain block pointers or allocate memory. */
typedef struct {
    float *left, *right;
    unsigned int frames;
} cp100fx_dsp_block_t;

typedef struct {
    unsigned int id;
    /* Before DMA only (or future explicitly quiesced exclusive ownership).
     * init: 1 prepared, 0 no resource, negative fault.
     * reset: 1 success, 0 failure; never called by runtime enable. */
    int (*init)(void);
    int (*reset)(void);
    /* True if a block is needed even if output remains dry (e.g. warmup). */
    int (*needs_process)(void);
    /* 1 changed samples, 0 unchanged, negative fault with block unchanged.
     * Single audio ISR owns processing/state; requests sampled per block. */
    int (*process)(cp100fx_dsp_block_t *block);
    /* Foreground: publish one aligned word only; 1 accepted, 0 unknown/invalid.
     * No load/reset, no waiting for ISR acknowledgement. */
    int (*set_parameter)(unsigned int parameter, unsigned int value);
} cp100fx_dsp_module_t;

void cp100fx_dsp_chain_init(void);
/* Foreground prepares effect control snapshots; never runs audio. */
void cp100fx_dsp_chain_service(void);
int cp100fx_dsp_set_parameter(unsigned int module, unsigned int parameter,
        unsigned int value);
/* Atomic internal parameter bundle; resources must already be admitted.
 * One foreground writer, one outstanding generation, nonzero id.
 * submit=1 means READY, applied_id changes only after the commit block.
 * Rejected submit does not expose a partial configuration to audio.
 * No SPI/model/IR transfer ABI in this API. */
typedef struct {unsigned module,parameter,value;} cp100fx_dsp_preset_param;
#define CP100FX_DSP_PRESET_MAX_PARAMS 256u
int cp100fx_dsp_preset_submit(unsigned id,const cp100fx_dsp_preset_param *params,unsigned count);
unsigned cp100fx_dsp_preset_pending(void);
unsigned cp100fx_dsp_preset_applied(void);
/* Deferred rejection (e.g. resource fault before commit), 0 if none. */
unsigned cp100fx_dsp_preset_rejected(void);
int cp100fx_dsp_preset_busy(void);
/* Internal publication barrier; read only from module mailbox code. */
int cp100fx_dsp_preset_held(void);
void cp100fx_dsp_chain_process(const int *rx_left, const int *rx_right,
        int *tx_left, int *tx_right, unsigned int frames);

/* Single ISR writer. Counts channel samples clipped at final output;
 * NaN at final output is silenced and counted separately. */
extern volatile unsigned int cp100fx_dsp_output_clips;
extern volatile unsigned int cp100fx_dsp_output_invalid;
#endif
