#include "spatial_memory.h"
#include "sdram_pool.h"
int cp100fx_spatial_memory_acquire(cp100fx_spatial_memory_t *m,
    unsigned voice,unsigned owner,unsigned words)
{
    float *p;
    if(!m||voice>=2u||!owner||!words||m->ring[voice]||
       m->owner[voice^1u]==owner)return 0;
    p=cp100fx_sdram_pool_allocate(owner,words);
    if(!p)return 0;
    m->ring[voice]=p;m->owner[voice]=owner;m->words[voice]=words;
    return 1;
}
int cp100fx_spatial_memory_release(cp100fx_spatial_memory_t *m,
    unsigned voice,int quiesced)
{
    if(!m||voice>=2u||!quiesced||!m->ring[voice]||
       !cp100fx_sdram_pool_release(m->owner[voice]))return 0;
    m->ring[voice]=0;m->owner[voice]=m->words[voice]=0u;return 1;
}
