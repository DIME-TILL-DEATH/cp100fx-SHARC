#ifndef NAM_PIPELINE_LOADER_H
#define NAM_PIPELINE_LOADER_H

#define NAM_N2P1_WORDS 12639ul

/* Once before DMA. No activation or processing. A failed RAM check leaves
 * staging unavailable while the normal gain-only audio path can still run. */
void nam_pipeline_memory_init(void);
unsigned long dm *nam_pipeline_staging(void);

/* Fill the complete staging buffer with numeric little-endian N2P1 words.
 * Normal builds prepare folded SRAM layout on successful load; N2P1 stays
 * canonical. Comparative profile builds load raw SRAM and prepare explicitly.
 * Exclusive ownership throughout load and subsequent mandatory nam_reset_c().
 * Never call from the audio callback or while inference is running. */
int nam_pipeline_load(const unsigned long dm *image, unsigned long words);

/* Foreground only, exclusive staging ownership from verify through install.
 * A step returns 0 (more work), 1 (complete) or -1 (invalid).
 * Install requires the audio module to be quiescent. Includes ring reset. */
void nam_verify_begin(unsigned long object_crc);
int nam_verify_step(void);
int nam_install_step(void);

#endif
