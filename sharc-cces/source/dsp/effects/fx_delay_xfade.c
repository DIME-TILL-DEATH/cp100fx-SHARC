#include "dsp_fx.h"
#if CP100FX_FX_HOST_EXTENDED
#include "fx_delay_xfade.h"
static int same(fx_delay_head a,fx_delay_head b)
{return a.period==b.period&&a.offset==b.offset;}
void fx_delay_heads_init(fx_delay_heads *s,unsigned period,unsigned offset)
{
    s->from=s->to=s->queued=(fx_delay_head){period,offset};s->remaining=0;
}
static void start(fx_delay_heads *s)
{
    if(!s->remaining&&!same(s->from,s->queued)){
        s->to=s->queued;s->remaining=FX_DELAY_XFADE_TICKS;
    }
}
void fx_delay_heads_request(fx_delay_heads *s,unsigned period,unsigned offset)
{
    s->queued=(fx_delay_head){period,offset};start(s);
}
/* Modulation is intentional vintage chorus-like pitch variation. The base
 * period stays constant for both heads over a Time transition. Preserve
 * legacy modulo-period modulation and second tap offset. */
static float read_tap(const legacy_delay_state *d,unsigned period,float ahead)
{
    unsigned k=(unsigned)ahead;
    float f=ahead-(float)k;
    unsigned rel=k%period,lag=period-rel;
    unsigned i=(d->forward+LEGACY_DELAY_RING_WORDS-lag)&(LEGACY_DELAY_RING_WORDS-1u);
    unsigned j=(d->forward+LEGACY_DELAY_RING_WORDS-(rel+1u==period?period:lag-1u))&(LEGACY_DELAY_RING_WORDS-1u);
    return d->ring[i]*(1.f-f)+d->ring[j]*f;
}
static legacy_rv_pair head(const legacy_delay_state *d,fx_delay_head h,float mod)
{
    legacy_rv_pair y={read_tap(d,h.period,mod),0};
    if(h.offset&&h.offset<h.period)y.b=read_tap(d,h.period,mod+(float)h.offset);
    return y;
}
legacy_rv_pair fx_delay_heads_read(fx_delay_heads *s,const legacy_delay_state *d,float mod)
{
    legacy_rv_pair a=head(d,s->from,mod);
    if(s->remaining){
        legacy_rv_pair b=head(d,s->to,mod);
        float g=(float)(FX_DELAY_XFADE_TICKS-s->remaining+1u)/FX_DELAY_XFADE_TICKS;
        a.a+=(b.a-a.a)*g;a.b+=(b.b-a.b)*g;
        if(!--s->remaining){s->from=s->to;start(s);}
    }
    return a;
}
#else
typedef int fx_delay_xfade_disabled;
#endif
