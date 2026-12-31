#ifndef CP100FX_SPATIAL_MEMORY_H
#define CP100FX_SPATIAL_MEMORY_H
/* Foreground only, over the existing qualified SDRAM pool. Zero-initialize
 * a lease before first acquire. Each voice has its own extent and owner ID.
 * No payload access; caller binds/clears the extent before publication.
 * Caller must prove ISR and DMA quiescence before releasing a voice. */
typedef struct {
    float *ring[2];
    unsigned owner[2], words[2];
} cp100fx_spatial_memory_t;
int cp100fx_spatial_memory_acquire(cp100fx_spatial_memory_t *m,
    unsigned voice,unsigned owner,unsigned words);
int cp100fx_spatial_memory_release(cp100fx_spatial_memory_t *m,
    unsigned voice,int quiesced);
#endif
