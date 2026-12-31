/* Research-only MONO reference. Function bodies preserved from the pinned
 * header-only reconstruction; see matching header and evidence docs. */
#include "oracle_kernel.h"
#include <string.h>
#include "legacy_dsp_utils.h"

float oracle_legacy_reverb_wet(uint8_t v) { return 0.1f*(v > 63u ? 1.0f : legacy_ctrl_square((float)v/63.0f)); }

float oracle_legacy_reverb_time_control(uint8_t v) { return sqrtf(legacy_ctrl_n(v)); }

float oracle_legacy_reverb_diffusion(uint8_t v) { return 0.7f*((127.0f-v)/127.0f); }

uint32_t oracle_legacy_reverb_predelay_control(uint8_t v) { return 129u*(uint32_t)v; }

float oracle_legacy_rv_k(int n) { return (float)n/127.0f; }

void oracle_legacy_rv_spring_time(oracle_legacy_rv_controls *c,unsigned v)
{
    const unsigned a[6]={21,19,20,17,16,13}, b[6]={71,75,76,83,87,95};
    c->spring[0]=(float)(127u-v)/16129.0f+1.0f/127.0f;
    for(unsigned i=0;i<6;i++) c->spring[i+1]=(float)(a[i]*v)/16129.0f+(float)b[i]/127.0f;
}

int oracle_legacy_rv_setup(oracle_legacy_rv_layout *p,unsigned type,float scale)
{
    static const unsigned plan_h[15]={214,342,105,644,4715,1246,3449,2360,2326,711,3976,1256,3429,1571,2442};
    static const unsigned plan_r[15]={191,304,93,573,4191,1107,3057,2098,2068,632,3534,1116,3048,1397,2171};
    static const unsigned lh[15]={1807,3803,5882,7444,9423,11159,13095,14882,17276,18738,20469,26293,22163,24705,28323};
    static const unsigned rh[15]={1046,2948,4901,6462,8393,10361,12074,14128,16273,17938,19526,21313,24961,23508,27336};
    static const unsigned lr[19]={1609,3384,5232,6619,8379,9913,11634,13222,15351,16651,18189,23366,19694,21954,25171,27408,32085,28053,29687};
    static const unsigned rr[19]={932,2623,4359,5747,7462,9212,10726,12552,14459,15939,17352,18940,22360,20890,24294,27634,32608,28658,31258};
    static const unsigned lp[11]={1807,3803,5882,7444,9423,17276,18738,20469,22163,24705,28323};
    static const unsigned rp[11]={1046,2948,4901,6462,8393,10361,16273,17938,19526,21313,23508};
    static const unsigned shifts[6][8]={{1000,3324,1338,2153,1124,3933,1635,2907},{1900,3999,2245,3079,2026,4900,2550,3850},{1953},{0},{290,2277,4277,6900,302,2077,4077,6400},{29,2277,4277,6900,402,1277,3277,6000}};
    if(type<1||type>6||!(scale>=0.3f&&scale<=6.0f)) return 0;
    *p=(oracle_legacy_rv_layout){0};p->type=type;if(type==4)return 1;
    const unsigned *plan=type==1||type==3?plan_h:plan_r;
    const unsigned *l=type==1?lh:type==3?lp:lr, *r=type==1?rh:type==3?rp:rr;
    p->count=type==2?19:type==3?11:15;
    unsigned next=13;
    for(unsigned i=0;i<15;i++){p->begin[i]=next;p->end[i]=next+(unsigned)(plan[i]*scale);next=p->end[i]+1;}
    p->last=next;
    for(unsigned i=0;i<p->count;i++){p->l[i]=(unsigned)(l[i]*scale);p->r[i]=(unsigned)(r[i]*scale);}
    for(unsigned i=0;i<8;i++)p->shift[i]=(unsigned)(shifts[type-1][i]*scale);
    p->mod[0]=(unsigned)((type==2?159:195)*scale);p->mod[1]=(unsigned)((type==2?189:228)*scale);
    return 1;
}

unsigned oracle_legacy_rv_index(const oracle_legacy_rv_state *s,unsigned off)
{ return (s->cursor+off)%ORACLE_LEGACY_RV_RING; }

float oracle_legacy_rv_rd(const oracle_legacy_rv_state *s,unsigned off)
{ return s->ring[oracle_legacy_rv_index(s,off)]; }

void oracle_legacy_rv_wr(oracle_legacy_rv_state *s,unsigned off,float a)
{ s->ring[oracle_legacy_rv_index(s,off)]=a; }

float oracle_legacy_rv_ap(oracle_legacy_rv_state *s,const oracle_legacy_rv_layout *p,unsigned i,float a,float g)
{ a-=g*oracle_legacy_rv_rd(s,p->end[i]);oracle_legacy_rv_wr(s,p->begin[i],a);return a*g+oracle_legacy_rv_rd(s,p->end[i]); }

float oracle_legacy_rv_damp(oracle_legacy_rv_state *s,const oracle_legacy_rv_controls *c,unsigned i,float a)
{ oracle_legacy_rv_wr(s,i,a);a=a*c->damp1+oracle_legacy_rv_rd(s,i+1)*c->damp2;oracle_legacy_rv_wr(s,i,a);return a; }

float oracle_legacy_rv_modap(oracle_legacy_rv_state *s,const oracle_legacy_rv_layout *p,const oracle_legacy_rv_controls *c,unsigned i,float a)
{
    float f=(c->phase>1?2-c->phase:c->phase)*(p->type>4?0:c->width);
    unsigned j=(unsigned)f, off=p->begin[i]+p->mod[i==3?0:1]+j;f-=j;
    float y=oracle_legacy_rv_rd(s,off)*(1-f)+oracle_legacy_rv_rd(s,off+1)*f;
    oracle_legacy_rv_wr(s,11,y);a-=c->diffusion*y;oracle_legacy_rv_wr(s,p->begin[i],a);
    return a*c->diffusion+oracle_legacy_rv_rd(s,11);
}

float oracle_legacy_rv_inj(const oracle_legacy_rv_state *s,const oracle_legacy_rv_layout *p,unsigned i,int n)
{ return oracle_legacy_rv_rd(s,p->last+p->shift[i])*oracle_legacy_rv_k(n); }

float oracle_legacy_rv_sum(const oracle_legacy_rv_state *s,const unsigned *t,const int8_t *w,unsigned n)
{ float a=0;for(unsigned i=0;i<n;i++)if(w[i])a+=oracle_legacy_rv_rd(s,t[i])*oracle_legacy_rv_k(w[i]);return a; }

legacy_rv_pair oracle_legacy_rv_spring(oracle_legacy_rv_state *s,const oracle_legacy_rv_controls *c,float a)
{
#define R(off) oracle_legacy_rv_rd(s,(off))
#define W(off,val) oracle_legacy_rv_wr(s,(off),(val))
#define K(n) oracle_legacy_rv_k(n)
#define ADD(off,n) (a+=R(off)*K(n))
#define LOAD(off,n) (a=R(off)*K(n))
#define STORE_SCALE(off,n) do {W(off,a);a*=K(n);} while(0)
#define STORE_ADD(off,n) do {W(off,a);a+=a*K(n);} while(0)
    a*=10;STORE_SCALE(23470,44);ADD(23494,-7);ADD(23512,4);STORE_SCALE(25172,127);ADD(25166,91);W(25165,a);
    LOAD(23519,25);ADD(23664,18);ADD(24174,-108);W(24161,a);
    LOAD(23848,11);ADD(24040,6);ADD(24183,-108);W(24175,a);
    LOAD(23664,18);ADD(23848,11);ADD(24198,108);W(24191,a);
    LOAD(24040,6);ADD(24190,-108);W(24184,a);
    LOAD(25165,127);ADD(24174,25);ADD(24183,-25);ADD(24190,-25);ADD(24202,-25);STORE_SCALE(25168,127);ADD(25169,-127);ADD(24204,124);STORE_SCALE(24203,62);ADD(25161,-25);STORE_SCALE(25174,127);
    LOAD(25163,99);ADD(25565,16);W(25162,a);ADD(25565,55);W(25172,a);
    static const unsigned tap[6]={4323,8299,12098,15292,18097,20282},dst[6]={2,4324,8300,12099,15293,18098};
    for(unsigned i=0;i<6;i++){
        a=-R(tap[i])*(i<3?c->spring[0]:K(1));ADD(20284+3*i,104);STORE_ADD(20283+3*i,127);
        a-=R(tap[i])*c->spring[i+1];ADD(25172,32);W(dst[i],a);
    }
    a=R(2231)+R(5433)+R(10095)+R(13561)+R(15751)+R(18098);ADD(21239,-90);STORE_SCALE(20301,90);ADD(21239,127);ADD(21903,-90);STORE_SCALE(21240,90);ADD(21903,127);STORE_ADD(25172,127);float left=a;
    a=R(2237)+R(5253)+R(10243)+R(13347)+R(15704)+R(18165);ADD(22821,-90);STORE_SCALE(21904,90);ADD(22821,127);ADD(23469,-90);STORE_SCALE(22822,90);STORE_ADD(25172,127);
#undef ADD
#undef LOAD
#undef STORE_SCALE
#undef STORE_ADD
    return (legacy_rv_pair){left,a};
}

legacy_rv_pair oracle_legacy_rv_core(oracle_legacy_rv_state *s,const oracle_legacy_rv_layout *p,const oracle_legacy_rv_controls *c,float x)
{
    static const int8_t wa[19]={64,-64,48,-64,48,64,-64,48,-64,48,64,-64,-64,48,49,44,-25,19,-25};
    static const int8_t wb[19]={64,-64,48,64,-64,48,-64,48,-64,64,48,-64,64,48,-64,-44,25,-32,19};
    static const int8_t pa[11]={64,-64,48,-64,48,-64,48,64,-64,48,0},pb[11]={64,-64,48,64,-64,48,-64,64,48,-64,48};
    if(p->type==4)return oracle_legacy_rv_spring(s,c,x);
    const unsigned t=p->type;const float g=c->diffusion,T=c->time;
    float a=x+R(3)*K(t==2||t==6?86:t==5?80:73);W(2,a);
    int n=t==2?125:126;a=a*K(n)-R(3)*K(n)+R(4)*K(125);W(3,a);a*=2;
    for(unsigned i=0;i<3;i++)a=oracle_legacy_rv_ap(s,p,i,a,g);
    W(p->last,a);
#define INJ(i,n) oracle_legacy_rv_inj(s,p,(i),(n))
#define END(i) R(p->end[i])
#define PUT(i) W(p->begin[i],a)
#define AP(i) (a=oracle_legacy_rv_ap(s,p,(i),a,g))
#define MOD(i,j) do {a=oracle_legacy_rv_damp(s,c,(j),a);a=oracle_legacy_rv_modap(s,p,c,(i),a);} while(0)
    if(t>4){
        int w[4]={64,38,25,38};if(t==6){w[0]=12;w[1]=25;w[2]=44;w[3]=64;}
        a=0;for(unsigned i=0;i<4;i++)a+=INJ(i,w[i]);MOD(3,5);PUT(4);
        a=END(4)*K(140);AP(5);PUT(6);a=END(6)*K(120);AP(7);PUT(8);
        a=0;for(unsigned i=0;i<4;i++)a+=INJ(i+4,w[i]);MOD(9,7);PUT(10);
    }else if(t==3){
        a=INJ(0,115)+END(12)*T;MOD(3,5);PUT(4);
        a=END(4)*T;AP(5);PUT(6);a=END(6)*T;AP(7);PUT(8);
        a=INJ(0,115)+END(6)*T;MOD(9,7);PUT(10);
    }else{
        int u=t==2?33:46,v=t==2?43:56,w=t==2?82:56;
        a=INJ(0,u)+INJ(1,v)+END(14)*T;MOD(3,5);PUT(4);
        a=INJ(2,56)+END(4)*T;AP(5);PUT(6);a=INJ(3,w)+END(6)*T;AP(7);PUT(8);
        a=INJ(4,u)+INJ(5,v)+END(8)*T;MOD(9,7);PUT(10);
    }
    a=END(10)*K(4)+R(10)*K(123);W(9,a);a*=K(-19);
    if(t>4)a+=END(10)*(t==6?1.504f:K(121));else a+=END(10)*T+(t==3?0:INJ(6,56));
    AP(11);PUT(12);
    if(t>4)a=END(12)*K(108)+END(12)*K(t==6?83:44);else a=END(12)*T+(t==3?0:INJ(7,t==2?82:56));
    AP(13);PUT(14);
#undef INJ
#undef END
#undef PUT
#undef AP
#undef MOD
#undef R
#undef W
#undef K
    return (legacy_rv_pair){oracle_legacy_rv_sum(s,p->l,t==3?pa:wa,p->count),oracle_legacy_rv_sum(s,p->r,t==3?pb:wb,p->count)};
}

void oracle_legacy_rv_advance(oracle_legacy_rv_state *s)
{ s->cursor=s->cursor?s->cursor-1u:ORACLE_LEGACY_RV_RING-1u; }

int oracle_legacy_rvd_valid(const oracle_legacy_rvd_controls *c)
{
    unsigned next=0;
    for(unsigned i=0;i<16;i++){
        unsigned n=c->comb_len[i];
        if(!n||n>ORACLE_LEGACY_RVD_COMB_WORDS||c->comb_base[i]!=next||n>ORACLE_LEGACY_RVD_WORDS-next)return 0;
        next+=n;
    }
    for(unsigned i=0;i<8;i++){
        unsigned n=c->ap_len[i];
        if(!n||n>ORACLE_LEGACY_RVD_AP_WORDS||c->ap_base[i]!=next||n>ORACLE_LEGACY_RVD_WORDS-next)return 0;
        next+=n;
    }
    return next==c->used_words;
}

float oracle_legacy_rvd_interpolate(const oracle_legacy_rvd_state *s,float off)
{
    unsigned n=(unsigned)off;float f=off-n;
    unsigned i=(s->cursor+n)&255u;
    return s->short_ring[i]*(1-f)+s->short_ring[(i+1)&255u]*f;
}

float oracle_legacy_rvd_bank(oracle_legacy_rvd_state *s,const oracle_legacy_rvd_controls *c,unsigned ch,float x)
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

legacy_rv_pair oracle_legacy_rvd_tick(oracle_legacy_rvd_state *s,const oracle_legacy_rvd_controls *c,float x)
{
    s->phase+=c->phase_step;if(s->phase>1)s->phase=0;
    float p=s->phase>=.5f?1-s->phase:s->phase;
    s->short_ring[s->cursor]=x;
    float in_a=oracle_legacy_rvd_interpolate(s,p*255),in_b=oracle_legacy_rvd_interpolate(s,(.5f-p)*255);
    legacy_rv_pair y={oracle_legacy_rvd_bank(s,c,0,in_a),oracle_legacy_rvd_bank(s,c,1,in_b)};
    s->cursor=(s->cursor-1u)&255u;
    return y;
}

unsigned oracle_legacy_rv_predelay_ticks(uint8_t v)
{ return 129u*v; }

float oracle_legacy_rv_pre_tick(oracle_legacy_rv_pre_state *s,float x,unsigned delay,float size_gain,float input_fade)
{
    s->ring[s->cursor]=x+x;
    float y=s->ring[(s->cursor+delay)&16383u]*size_gain;
    s->cursor=(s->cursor-1u)&16383u;
    return y*input_fade;
}

void oracle_legacy_rv_post_tick(oracle_legacy_rv_state *s,oracle_legacy_rv_controls *c,float phase_step)
{
    c->phase+=phase_step;if(c->phase>2.0f)c->phase=0.0f;
    oracle_legacy_rv_advance(s);
}

float oracle_legacy_rv_n(unsigned v){return (float)v/127.0f;}

unsigned oracle_legacy_rvd_size_word(unsigned v){return (unsigned)(24+80*sqrtf(oracle_legacy_rv_n(v)));}

float oracle_legacy_rvd_scale(unsigned size_word)
{
    float p=((float)size_word-64.0f)/64.0f;if(p>0)p*=2;
    return powf(10.0f,p);
}

void oracle_legacy_rvd_lengths(oracle_legacy_rvd_controls *c,float scale)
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

float oracle_legacy_rvd_decay_seconds(unsigned v){return powf(60.0f,oracle_legacy_rv_n(v))-.97f;}

void oracle_legacy_rvd_gains(oracle_legacy_rvd_controls *c,unsigned v)
{
    float t=oracle_legacy_rvd_decay_seconds(v);
    for(unsigned i=0;i<16;i++)c->gain[i]=-expf(logf(.001f)*((float)c->comb_len[i]/24000.0f)/t);
}

float oracle_legacy_rvd_damping(unsigned v)
{
    unsigned raw=(unsigned)(115.0f*powf(oracle_legacy_rv_n(v),.2f));
    return raw<=64?0.0f:(float)(raw-64)/64.1f;
}

