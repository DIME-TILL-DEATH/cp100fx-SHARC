#ifndef FX_REVERB_NETWORK_H
#define FX_REVERB_NETWORK_H
#include "reverb_common.h"
#define LEGACY_RV_RING 196608u
typedef struct { float *ring; uint32_t cursor; } legacy_rv_state;

typedef struct { unsigned type, count, begin[15], end[15], last, l[19], r[19], shift[8], mod[2]; } legacy_rv_layout;

typedef struct { float time, diffusion, damp1, damp2, phase, width; } legacy_rv_controls;

int legacy_rv_setup(legacy_rv_layout *p,unsigned type,float scale);

/* Validated layout offsets and cursor are each < LEGACY_RV_RING. */
static inline unsigned legacy_rv_index(const legacy_rv_state *s,unsigned off)
{ unsigned i=s->cursor+off;return i>=LEGACY_RV_RING?i-LEGACY_RV_RING:i; }

static inline float legacy_rv_rd(const legacy_rv_state *s,unsigned off)
{ return s->ring[legacy_rv_index(s,off)]; }

static inline void legacy_rv_wr(legacy_rv_state *s,unsigned off,float a)
{ s->ring[legacy_rv_index(s,off)]=a; }

static inline float legacy_rv_ap(legacy_rv_state *s,const legacy_rv_layout *p,unsigned i,float a,float g)
{ a-=g*legacy_rv_rd(s,p->end[i]);legacy_rv_wr(s,p->begin[i],a);return a*g+legacy_rv_rd(s,p->end[i]); }

static inline float legacy_rv_damp(legacy_rv_state *s,const legacy_rv_controls *c,unsigned i,float a)
{ legacy_rv_wr(s,i,a);a=a*c->damp1+legacy_rv_rd(s,i+1)*c->damp2;legacy_rv_wr(s,i,a);return a; }

static inline float legacy_rv_modap(legacy_rv_state *s,const legacy_rv_layout *p,const legacy_rv_controls *c,unsigned i,float a)
{
    float f=(c->phase>1?2-c->phase:c->phase)*(p->type>4?0:c->width);
    unsigned j=(unsigned)f, off=p->begin[i]+p->mod[i==3?0:1]+j;f-=j;
    float y=legacy_rv_rd(s,off)*(1-f)+legacy_rv_rd(s,off+1)*f;
    legacy_rv_wr(s,11,y);a-=c->diffusion*y;legacy_rv_wr(s,p->begin[i],a);
    return a*c->diffusion+legacy_rv_rd(s,11);
}

static inline float legacy_rv_inj(const legacy_rv_state *s,const legacy_rv_layout *p,unsigned i,int n)
{ return legacy_rv_rd(s,p->last+p->shift[i])*legacy_rv_k(n); }

static inline float legacy_rv_sum(const legacy_rv_state *s,const unsigned *t,const fx_i8 *w,unsigned n)
{ float a=0;for(unsigned i=0;i<n;i++)if(w[i])a+=legacy_rv_rd(s,t[i])*legacy_rv_k(w[i]);return a; }

/* Two independent ordered reductions over the same tap count. */
static inline legacy_rv_pair legacy_rv_sum_pair(const legacy_rv_state *s,const unsigned *l,const unsigned *r,
                                                const fx_i8 *wa,const fx_i8 *wb,unsigned n)
{
    float a=0.f,b=0.f;
    for(unsigned i=0;i<n;i++){
        if(wa[i])a+=legacy_rv_rd(s,l[i])*legacy_rv_k(wa[i]);
        if(wb[i])b+=legacy_rv_rd(s,r[i])*legacy_rv_k(wb[i]);
    }
    return (legacy_rv_pair){a,b};
}
/* Nonlinear modes never advance modulation phase and width is zero.
 * Preserve both reads and zero arithmetic for signed-zero parity. */
static inline float legacy_rv_fixed_ap(legacy_rv_state *s,const legacy_rv_layout *p,const legacy_rv_controls *c,unsigned i,float a)
{
    unsigned off=p->begin[i]+p->mod[i==3?0:1];
    float y=legacy_rv_rd(s,off)*1.f+legacy_rv_rd(s,off+1)*0.f;
    legacy_rv_wr(s,11,y);a-=c->diffusion*y;legacy_rv_wr(s,p->begin[i],a);
    return a*c->diffusion+legacy_rv_rd(s,11);
}

legacy_rv_pair legacy_rv_spatial_core(legacy_rv_state *s,const legacy_rv_layout *p,const legacy_rv_controls *c,float x);
legacy_rv_pair legacy_rv_nonlinear_core(legacy_rv_state *s,const legacy_rv_layout *p,const legacy_rv_controls *c,float x);
void legacy_rv_advance(legacy_rv_state *s);
void legacy_rv_post_tick(legacy_rv_state *s,legacy_rv_controls *c,float phase_step);
#endif
