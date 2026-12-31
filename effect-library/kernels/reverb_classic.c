/* Split from dev aab5389 legacy_reverb.c; arithmetic order retained. */
#include "reverb_classic.h"
#include "legacy_dsp_utils.h"
int legacy_rvd_valid(const legacy_rvd_controls *c)
{
    unsigned next=0;
    for(unsigned i=0;i<16;i++){
        unsigned n=c->comb_len[i];
        if(!n||n>LEGACY_RVD_COMB_WORDS||c->comb_base[i]!=next||n>LEGACY_RVD_WORDS-next)return 0;
        next+=n;
    }
    for(unsigned i=0;i<8;i++){
        unsigned n=c->ap_len[i];
        if(!n||n>LEGACY_RVD_AP_WORDS||c->ap_base[i]!=next||n>LEGACY_RVD_WORDS-next)return 0;
        next+=n;
    }
    return next==c->used_words;
}

float legacy_rvd_interpolate(const legacy_rvd_state *s,float off)
{
    unsigned n=(unsigned)off;float f=off-n;
    unsigned i=(s->cursor+n)&255u;
    return s->short_ring[i]*(1-f)+s->short_ring[(i+1)&255u]*f;
}

float legacy_rvd_bank(legacy_rvd_state *s,const legacy_rvd_controls *c,unsigned ch,float x)
{
    float a=0;
    for(unsigned j=0;j<8;j++){
        unsigned i=8*ch+j,k=c->comb_base[i]+s->comb_pos[i];
        float y=s->ring[k];a+=y;
        float gain=c->alternate?-1.0f:c->gain[i];
        s->history[i]=(1-c->damping)*(gain*y)+c->damping*s->history[i];
        s->ring[k]=s->history[i]+x;
        if(++s->comb_pos[i]>=c->comb_len[i])s->comb_pos[i]=0;
    }
    for(unsigned j=0;j<4;j++){
        unsigned i=4*ch+j,k=c->ap_base[i]+s->ap_pos[i];
        float y=s->ring[k],u=a+0.7f*y;s->ring[k]=u;a=y-0.7f*u;
        if(++s->ap_pos[i]>=c->ap_len[i])s->ap_pos[i]=0;
    }
    return a;
}

legacy_rv_pair legacy_rvd_tick(legacy_rvd_state *s,const legacy_rvd_controls *c,float x)
{
    s->phase+=c->phase_step;if(s->phase>1)s->phase=0;
    float p=s->phase>=.5f?1-s->phase:s->phase;
    s->short_ring[s->cursor]=x;
    float in_a=legacy_rvd_interpolate(s,p*255),in_b=legacy_rvd_interpolate(s,(.5f-p)*255);
    legacy_rv_pair y={legacy_rvd_bank(s,c,0,in_a),legacy_rvd_bank(s,c,1,in_b)};
    s->cursor=(s->cursor-1u)&255u;
    return y;
}

void legacy_rvd_lengths(legacy_rvd_controls *c,float scale)
{
    static const unsigned comb[8]={1116,1188,1277,1356,1422,1491,1557,1617},ap[4]={225,341,441,556};
    for(unsigned i=0;i<16;i++){
        float x=comb[i%8]*scale;if(i>8)x+=23.0f;
        c->comb_len[i]=(unsigned)(fmaxf(10.0f,x*.5f)+.5f);
    }
    for(unsigned i=0;i<8;i++){
        float x=ap[i%4]*scale;if(i>4)x+=23.0f;
        c->ap_len[i]=(unsigned)(x*.5f+.5f);
    }
    c->used_words=0;
    for(unsigned i=0;i<16;i++){c->comb_base[i]=c->used_words;c->used_words+=c->comb_len[i];}
    for(unsigned i=0;i<8;i++){c->ap_base[i]=c->used_words;c->used_words+=c->ap_len[i];}
}

float legacy_rvd_decay_seconds(unsigned v){return powf(60.0f,legacy_rv_n(v))-.97f;}

void legacy_rvd_gains(legacy_rvd_controls *c,unsigned v)
{
    float t=legacy_rvd_decay_seconds(v);
    for(unsigned i=0;i<16;i++)c->gain[i]=-expf(logf(.001f)*((float)c->comb_len[i]/24000.0f)/t);
}

float legacy_rvd_damping(unsigned v)
{
    unsigned raw=(unsigned)(115.0f*powf(legacy_rv_n(v),.2f));
    return raw<=64?0.0f:(float)(raw-64)/64.1f;
}

