#ifndef CP100FX_SPRING_FIRA_WINDOW_H
#define CP100FX_SPRING_FIRA_WINDOW_H

/* Pure geometry for the proposed 24 kHz early FIR. No hardware ownership,
 * register access, memory allocation or scheduler policy. Caller binds a
 * zeroed, exclusive DMA-visible ring and does not modify it while in flight. */
#define CP100FX_SPRING_FIRA_FRAMES 16u
#define CP100FX_SPRING_FIRA_MAX_TAPS 2048u
static inline unsigned cp100fx_spring_fira_ring_words(unsigned taps)
{
    return taps && taps<=CP100FX_SPRING_FIRA_MAX_TAPS ?
        taps+CP100FX_SPRING_FIRA_FRAMES-1u : 0u;
}
/* Write one half-rate window. The advanced cursor is the oldest sample
 * of the entire N+W-1 window, matching board/fira.h's causal contract. */
static inline int cp100fx_spring_fira_push(float *ring,unsigned length,
    unsigned taps,unsigned *cursor,const float *input)
{
    unsigned n=cp100fx_spring_fira_ring_words(taps),w;
    if(!ring||!cursor||!input||!n||length!=n||*cursor>=n)return 0;
    w=*cursor;
    for(unsigned i=0u;i<CP100FX_SPRING_FIRA_FRAMES;++i){
        ring[w]=input[i];
        if(++w==n)w=0u;
    }
    *cursor=w;
    return 1;
}
#endif
