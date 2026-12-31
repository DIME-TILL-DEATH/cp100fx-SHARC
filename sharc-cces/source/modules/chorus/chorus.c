#include "chorus.h"
#include "../common/fx_filter_hot.h"
#include "../../config.h"
#include <float.h>
#include <string.h>

static void stereo_state_get_controls(const cp100fx_chorus_instance_t *s, cp100fx_chorus_controls_t *c);
static int prepare_controls(cp100fx_chorus_controls_t *c, unsigned parameter, unsigned value);
static void stereo_state_apply(cp100fx_chorus_instance_t *s, const cp100fx_chorus_controls_t *c);
static void stereo_state_init(cp100fx_chorus_instance_t *s);
static void stereo_state_reset(cp100fx_chorus_instance_t *s);
static int stereo_state_process(cp100fx_chorus_instance_t *s,fx_block b);
static void mono_state_init(cp100fx_chorus_mono_instance_t *s);
static void mono_state_reset(cp100fx_chorus_mono_instance_t *s);
static void mono_state_get_controls(const cp100fx_chorus_mono_instance_t *s, cp100fx_chorus_controls_t *c);
static void mono_state_apply(cp100fx_chorus_mono_instance_t *s, const cp100fx_chorus_controls_t *c);
static int mono_state_process(cp100fx_chorus_mono_instance_t *s, float *left, unsigned frames);
/* Native hot path, same arithmetic as the legacy oracle. */
static inline float chorus_triangle_hot(float phase)
{
    float t=2.f*phase;return t<1.f?t:2.f-t;
}
static inline float hot_legacy_chorus_tap(const legacy_chorus_state *s,const legacy_chorus_controls *c,float lfo)
{
    float off=lfo*c->width;
    unsigned n=(unsigned)off,i=(s->cursor+c->delay+n)&2047u;
    float frac=off-(float)n;
    return s->ring[i]*(1.0f-frac)+s->ring[(i+1u)&2047u]*frac;
}

static inline float hot_legacy_chorus_detune_tap(const legacy_chorus_state *s,float p,const float win[1024])
{
    float off=2047.0f*p;
    unsigned n=(unsigned)off,i=(s->cursor+n)&2047u;
    float frac=off-(float)n;
    return (s->ring[i]*(1.0f-frac)+s->ring[(i+1u)&2047u]*frac)*win[n<1024u?n:2047u-n];
}

static inline float hot_legacy_chorus_half_shift(float p)
{p+=.5f;return p>1.0f?p-1.0f:p;}

static inline void hot_chorus_input(legacy_chorus_state *s,const legacy_chorus_controls *c,float in)
{
    float h=cp100fx_first_order_hot(&s->hp,&c->hp,in);
    s->phase+=c->step;if(s->phase>1.f)s->phase=0.f;
    if(c->type==6u){
        /* Exact startup float32 constants C0068..6A, C006C..6E. */
        const legacy_first_order_coeff hp={0x1.feab8cp-1f,-0x1.feab8cp-1f,0x1.fd571ap-1f};
        const legacy_first_order_coeff lp={0x1.86882p-3f,0x1.86882p-3f,0x1.3cbbeep-1f};
        h=cp100fx_first_order_hot(&s->mid_hp,&hp,h);
        h=cp100fx_first_order_hot(&s->mid_lp,&lp,h);
    }
    s->ring[s->cursor]=h;
}

#if CP100FX_CHORUS_TRIPLE_PROBE
/* Candidate keeps float32 intermediate tap/sum boundaries explicit.
 * Measure against restored original rows in the same target binary. */
static inline float hot_chorus_three_taps(legacy_chorus_state *s,const legacy_chorus_controls *c)
{
    float lfo[3];
    cp100fx_lfo_normalized3((unsigned)(s->phase*65535.0f),lfo);
    volatile float a=hot_legacy_chorus_tap(s,c,lfo[0]);
    volatile float b=hot_legacy_chorus_tap(s,c,lfo[1]);
    volatile float sum=a+b;
    volatile float z=hot_legacy_chorus_tap(s,c,lfo[2]);
    sum=sum+z;
    s->held_mod=lfo[1];
    return .5f*sum;
}
/* Block-specialized triple path, all tap interpolation and sum grouping
 * retained. Keep explicit float32 LFO/tap/sum boundaries as in variant 6/7.
 * The base is common to all heads; only the fractional offset varies. */
static inline float triple_tap_base(const float *ring,unsigned base,float width,float lfo)
{
    float off=lfo*width;
    unsigned n=(unsigned)off,i=(base+n)&2047u;
    float frac=off-(float)n;
    return ring[i]*(1.f-frac)+ring[(i+1u)&2047u]*frac;
}
static inline float triple_block_sample(legacy_chorus_state *s,const legacy_chorus_controls *c,float in)
{
    float h=cp100fx_first_order_hot(&s->hp,&c->hp,in);
    s->phase+=c->step;if(s->phase>1.f)s->phase=0.f;
    s->ring[s->cursor]=h;
    unsigned index=(unsigned)(s->phase*65535.0f),base=s->cursor+c->delay;
    volatile float l0=cp100fx_lfo_normalized_hot(index);
    volatile float l1=cp100fx_lfo_normalized_hot(index+21845u);
    volatile float l2=cp100fx_lfo_normalized_hot(index+43690u);
    volatile float a=triple_tap_base(s->ring,base,c->width,l0);
    volatile float b=triple_tap_base(s->ring,base,c->width,l1);
    volatile float sum=a+b;
    volatile float z=triple_tap_base(s->ring,base,c->width,l2);
    sum=sum+z;s->held_mod=l1;
    return .5f*sum;
}
#endif

static inline float hot_chorus_detune(const legacy_chorus_state *s,float p,const float *win)
{
    return hot_legacy_chorus_detune_tap(s,p,win)+
           hot_legacy_chorus_detune_tap(s,hot_legacy_chorus_half_shift(p),win);
}

static inline void hot_chorus_advance(legacy_chorus_state *s,const legacy_chorus_controls *c)
{
    if(c->enabled){if(s->ramp<1.f)s->ramp+=.01f;}
    else{if(s->ramp>0.f)s->ramp-=.01f;if(s->ramp<0.f)s->ramp=0.f;}
    s->cursor=(s->cursor-1u)&2047u;
}

static inline legacy_chorus_pair hot_legacy_chorus_tick(legacy_chorus_state *s,const legacy_chorus_controls *c,
    legacy_chorus_pair in,const float *win)
{
    if(c->type<1u||c->type>6u)return in;
    hot_chorus_input(s,c,in.a);
    float a,b;
    if(c->type<=2u){
        float t=chorus_triangle_hot(s->phase);
        b=hot_legacy_chorus_tap(s,c,t);
        s->held_mod=1.0f-t;
        a=c->type==1u?b:hot_legacy_chorus_tap(s,c,s->held_mod);
#if CP100FX_CHORUS_TRIPLE_PROBE
    }else if(c->type<=4u){
        b=hot_chorus_three_taps(s,c);
        a=c->type==3u?b:-b;
#endif
    }else if(c->type==5u){
        float p=s->phase,q=1.0f-p;
        b=hot_chorus_detune(s,p,win);
        a=hot_chorus_detune(s,q,win);
    }else{
        /* The first integer read is discarded. Second read uses retained
         * C0061, even in this apparently static mode. Do not zero it. */
        s->held_mod=.5f;a=hot_legacy_chorus_tap(s,c,s->held_mod);b=-a;
    }
    legacy_chorus_pair y=in;
    if(c->enabled){
        /* Original normal path reads the second raw slot for BOTH dry terms. */
        float dry=in.b*c->dry;
        y.a=dry+(a*c->wet)*s->ramp;
        y.b=dry+(b*c->wet)*s->ramp;
    }
    hot_chorus_advance(s,c);
    return y;
}


static inline float hot_legacy_chorus_tick_mono(legacy_chorus_state *s,const legacy_chorus_controls *c,
    float in,const float *win)
{
    if(c->type<1u||c->type>6u)return in;
    hot_chorus_input(s,c,in);
    float a;
    if(c->type<=2u){
        float t=chorus_triangle_hot(s->phase);
        s->held_mod=1.0f-t;
        a=hot_legacy_chorus_tap(s,c,c->type==1u?t:s->held_mod);
#if CP100FX_CHORUS_TRIPLE_PROBE
    }else if(c->type<=4u){
        float sum=hot_chorus_three_taps(s,c);
        a=c->type==3u?sum:-sum;
#endif
    }else if(c->type==5u){
        a=hot_chorus_detune(s,1.0f-s->phase,win);
    }else{
        s->held_mod=.5f;
        a=hot_legacy_chorus_tap(s,c,s->held_mod);
    }
    float y=c->enabled?in*c->dry+(a*c->wet)*s->ramp:in;
    hot_chorus_advance(s,c);
    return y;
}

/* Exact first half of the symmetric detune window. */
static const float window[1024]={
    0.000000000e+0f, 3.126526996e-2f, 4.421576858e-2f, 5.415303633e-2f, 6.253053993e-2f, 6.991127133e-2f, 7.658395916e-2f, 8.272012323e-2f,
    8.843153715e-2f, 9.379580617e-2f, 9.886946529e-2f, 1.036951691e-1f, 1.083060727e-1f, 1.127285361e-1f, 1.169839352e-1f, 1.210898757e-1f,
    1.250610799e-1f, 1.289100051e-1f, 1.326473057e-1f, 1.362821609e-1f, 1.398225427e-1f, 1.432754695e-1f, 1.466471255e-1f, 1.499429792e-1f,
    1.531679183e-1f, 1.563263535e-1f, 1.594222188e-1f, 1.624591053e-1f, 1.654402465e-1f, 1.683686227e-1f, 1.712469459e-1f, 1.740776598e-1f,
    1.768630743e-1f, 1.796053052e-1f, 1.823062748e-1f, 1.849678457e-1f, 1.875916123e-1f, 1.901792139e-1f, 1.927320659e-1f, 1.952515543e-1f,
    1.977389306e-1f, 2.001954168e-1f, 2.026221007e-1f, 2.050200850e-1f, 2.073903382e-1f, 2.097337991e-1f, 2.120513767e-1f, 2.143438905e-1f,
    2.166121453e-1f, 2.188568860e-1f, 2.210788429e-1f, 2.232786864e-1f, 2.254570723e-1f, 2.276145965e-1f, 2.297518700e-1f, 2.318694443e-1f,
    2.339678705e-1f, 2.360476106e-1f, 2.381092012e-1f, 2.401530892e-1f, 2.421797514e-1f, 2.441895753e-1f, 2.461829782e-1f, 2.481603920e-1f,
    2.501221597e-1f, 2.520686686e-1f, 2.540002763e-1f, 2.559172511e-1f, 2.578200102e-1f, 2.597088218e-1f, 2.615840137e-1f, 2.634458244e-1f,
    2.652946115e-1f, 2.671305835e-1f, 2.689540386e-1f, 2.707651854e-1f, 2.725643218e-1f, 2.743516266e-1f, 2.761273682e-1f, 2.778917849e-1f,
    2.796450853e-1f, 2.813874185e-1f, 2.831190825e-1f, 2.848401666e-1f, 2.865509391e-1f, 2.882515490e-1f, 2.899422050e-1f, 2.916230261e-1f,
    2.932942510e-1f, 2.949559689e-1f, 2.966083884e-1f, 2.982516885e-1f, 2.998859584e-1f, 3.015113473e-1f, 3.031280637e-1f, 3.047361672e-1f,
    3.063358366e-1f, 3.079271913e-1f, 3.095103800e-1f, 3.110854924e-1f, 3.126527071e-1f, 3.142120540e-1f, 3.157637417e-1f, 3.173078299e-1f,
    3.188444376e-1f, 3.203736842e-1f, 3.218956590e-1f, 3.234104514e-1f, 3.249182105e-1f, 3.264189959e-1f, 3.279129267e-1f, 3.294000626e-1f,
    3.308804929e-1f, 3.323543966e-1f, 3.338217437e-1f, 3.352826834e-1f, 3.367372453e-1f, 3.381856084e-1f, 3.396277726e-1f, 3.410638273e-1f,
    3.424938917e-1f, 3.439179659e-1f, 3.453361690e-1f, 3.467486203e-1f, 3.481553197e-1f, 3.495563567e-1f, 3.509517610e-1f, 3.523416817e-1f,
    3.537261486e-1f, 3.551051915e-1f, 3.564789295e-1f, 3.578473628e-1f, 3.592106104e-1f, 3.605686724e-1f, 3.619216681e-1f, 3.632695973e-1f,
    3.646125495e-1f, 3.659505844e-1f, 3.672837615e-1f, 3.686121106e-1f, 3.699356914e-1f, 3.712545037e-1f, 3.725686967e-1f, 3.738782406e-1f,
    3.751832247e-1f, 3.764837086e-1f, 3.777796924e-1f, 3.790712357e-1f, 3.803584278e-1f, 3.816412389e-1f, 3.829197884e-1f, 3.841940761e-1f,
    3.854641318e-1f, 3.867300451e-1f, 3.879917860e-1f, 3.892494738e-1f, 3.905031085e-1f, 3.917527199e-1f, 3.929983377e-1f, 3.942400515e-1f,
    3.954778612e-1f, 3.967117965e-1f, 3.979419172e-1f, 3.991682529e-1f, 4.003908336e-1f, 4.016096890e-1f, 4.028248191e-1f, 4.040363133e-1f,
    4.052442014e-1f, 4.064485133e-1f, 4.076492488e-1f, 4.088464379e-1f, 4.100401700e-1f, 4.112304151e-1f, 4.124172330e-1f, 4.136006534e-1f,
    4.147806764e-1f, 4.159573615e-1f, 4.171307385e-1f, 4.183008075e-1f, 4.194675982e-1f, 4.206311703e-1f, 4.217915535e-1f, 4.229487181e-1f,
    4.241027534e-1f, 4.252536595e-1f, 4.264014363e-1f, 4.275461435e-1f, 4.286877811e-1f, 4.298264086e-1f, 4.309620261e-1f, 4.320946336e-1f,
    4.332242906e-1f, 4.343509972e-1f, 4.354748428e-1f, 4.365957379e-1f, 4.377137721e-1f, 4.388289750e-1f, 4.399413466e-1f, 4.410509169e-1f,
    4.421576858e-1f, 4.432617128e-1f, 4.443629682e-1f, 4.454615116e-1f, 4.465573728e-1f, 4.476505518e-1f, 4.487410486e-1f, 4.498289227e-1f,
    4.509141445e-1f, 4.519967437e-1f, 4.530768096e-1f, 4.541542828e-1f, 4.552291930e-1f, 4.563015997e-1f, 4.573714435e-1f, 4.584388435e-1f,
    4.595037401e-1f, 4.605661929e-1f, 4.616261721e-1f, 4.626837373e-1f, 4.637388885e-1f, 4.647916555e-1f, 4.658420384e-1f, 4.668900371e-1f,
    4.679357409e-1f, 4.689790606e-1f, 4.700200856e-1f, 4.710587859e-1f, 4.720952213e-1f, 4.731293917e-1f, 4.741612971e-1f, 4.751909375e-1f,
    4.762184024e-1f, 4.772436321e-1f, 4.782666564e-1f, 4.792875350e-1f, 4.803061783e-1f, 4.813227057e-1f, 4.823371172e-1f, 4.833493531e-1f,
    4.843595028e-1f, 4.853675067e-1f, 4.863734543e-1f, 4.873773158e-1f, 4.883791506e-1f, 4.893788993e-1f, 4.903765917e-1f, 4.913722873e-1f,
    4.923659563e-1f, 4.933576286e-1f, 4.943473041e-1f, 4.953350425e-1f, 4.963207841e-1f, 4.973045588e-1f, 4.982863963e-1f, 4.992663264e-1f,
    5.002443194e-1f, 5.012204051e-1f, 5.021945834e-1f, 5.031669140e-1f, 5.041373372e-1f, 5.051059127e-1f, 5.060726404e-1f, 5.070375204e-1f,
    5.080005527e-1f, 5.089616776e-1f, 5.099211335e-1f, 5.108787417e-1f, 5.118345022e-1f, 5.127885938e-1f, 5.137408376e-1f, 5.146912932e-1f,
    5.156400204e-1f, 5.165870190e-1f, 5.175323486e-1f, 5.184758306e-1f, 5.194176435e-1f, 5.203577876e-1f, 5.212962031e-1f, 5.222329497e-1f,
    5.231680274e-1f, 5.241013765e-1f, 5.250331759e-1f, 5.259632468e-1f, 5.268916488e-1f, 5.278185010e-1f, 5.287437439e-1f, 5.296672583e-1f,
    5.305892229e-1f, 5.315095782e-1f, 5.324283838e-1f, 5.333455205e-1f, 5.342611670e-1f, 5.351752043e-1f, 5.360877514e-1f, 5.369986296e-1f,
    5.379080772e-1f, 5.388159156e-1f, 5.397222042e-1f, 5.406270623e-1f, 5.415303707e-1f, 5.424321890e-1f, 5.433324575e-1f, 5.442312360e-1f,
    5.451286435e-1f, 5.460244417e-1f, 5.469188094e-1f, 5.478118062e-1f, 5.487032533e-1f, 5.495932698e-1f, 5.504819155e-1f, 5.513690710e-1f,
    5.522547364e-1f, 5.531390905e-1f, 5.540220141e-1f, 5.549035072e-1f, 5.557835698e-1f, 5.566622615e-1f, 5.575395823e-1f, 5.584155917e-1f,
    5.592901707e-1f, 5.601633787e-1f, 5.610352159e-1f, 5.619056821e-1f, 5.627748370e-1f, 5.636426210e-1f, 5.645091534e-1f, 5.653743148e-1f,
    5.662381649e-1f, 5.671006441e-1f, 5.679618120e-1f, 5.688217282e-1f, 5.696803331e-1f, 5.705376267e-1f, 5.713936687e-1f, 5.722483993e-1f,
    5.731018782e-1f, 5.739540458e-1f, 5.748050213e-1f, 5.756546855e-1f, 5.765030980e-1f, 5.773502588e-1f, 5.781962276e-1f, 5.790409446e-1f,
    5.798844099e-1f, 5.807265639e-1f, 5.815676451e-1f, 5.824074149e-1f, 5.832460523e-1f, 5.840834379e-1f, 5.849196315e-1f, 5.857546926e-1f,
    5.865885019e-1f, 5.874210596e-1f, 5.882525444e-1f, 5.890828371e-1f, 5.899119377e-1f, 5.907399058e-1f, 5.915666223e-1f, 5.923923254e-1f,
    5.932167768e-1f, 5.940401554e-1f, 5.948623419e-1f, 5.956833959e-1f, 5.965033770e-1f, 5.973221064e-1f, 5.981398225e-1f, 5.989564061e-1f,
    5.997719169e-1f, 6.005862355e-1f, 6.013994813e-1f, 6.022116542e-1f, 6.030226946e-1f, 6.038326621e-1f, 6.046414971e-1f, 6.054493189e-1f,
    6.062561274e-1f, 6.070617437e-1f, 6.078663468e-1f, 6.086698174e-1f, 6.094723344e-1f, 6.102737188e-1f, 6.110740900e-1f, 6.118733883e-1f,
    6.126716733e-1f, 6.134688854e-1f, 6.142650843e-1f, 6.150602698e-1f, 6.158543825e-1f, 6.166475415e-1f, 6.174395680e-1f, 6.182307005e-1f,
    6.190207601e-1f, 6.198098660e-1f, 6.205978990e-1f, 6.213849783e-1f, 6.221709847e-1f, 6.229560375e-1f, 6.237401962e-1f, 6.245232821e-1f,
    6.253054142e-1f, 6.260865331e-1f, 6.268667579e-1f, 6.276459098e-1f, 6.284241080e-1f, 6.292014122e-1f, 6.299777031e-1f, 6.307530403e-1f,
    6.315274835e-1f, 6.323009729e-1f, 6.330734491e-1f, 6.338450313e-1f, 6.346156597e-1f, 6.353853345e-1f, 6.361541748e-1f, 6.369220018e-1f,
    6.376888752e-1f, 6.384548545e-1f, 6.392199397e-1f, 6.399841309e-1f, 6.407473683e-1f, 6.415097117e-1f, 6.422711611e-1f, 6.430316567e-1f,
    6.437913179e-1f, 6.445500255e-1f, 6.453078985e-1f, 6.460648775e-1f, 6.468209028e-1f, 6.475760937e-1f, 6.483303905e-1f, 6.490839124e-1f,
    6.498364210e-1f, 6.505881548e-1f, 6.513389349e-1f, 6.520888805e-1f, 6.528379917e-1f, 6.535862088e-1f, 6.543336511e-1f, 6.550801992e-1f,
    6.558258533e-1f, 6.565706730e-1f, 6.573146582e-1f, 6.580578089e-1f, 6.588001251e-1f, 6.595415473e-1f, 6.602821946e-1f, 6.610220075e-1f,
    6.617609859e-1f, 6.624992490e-1f, 6.632365584e-1f, 6.639730930e-1f, 6.647087932e-1f, 6.654436588e-1f, 6.661777496e-1f, 6.669110060e-1f,
    6.676434875e-1f, 6.683751345e-1f, 6.691060066e-1f, 6.698361039e-1f, 6.705653667e-1f, 6.712938547e-1f, 6.720215082e-1f, 6.727483869e-1f,
    6.734744906e-1f, 6.741998196e-1f, 6.749243736e-1f, 6.756482124e-1f, 6.763712168e-1f, 6.770934463e-1f, 6.778149009e-1f, 6.785355806e-1f,
    6.792555451e-1f, 6.799747348e-1f, 6.806931496e-1f, 6.814107299e-1f, 6.821276546e-1f, 6.828438044e-1f, 6.835591793e-1f, 6.842738390e-1f,
    6.849877834e-1f, 6.857009530e-1f, 6.864132881e-1f, 6.871249676e-1f, 6.878359318e-1f, 6.885461211e-1f, 6.892556548e-1f, 6.899644136e-1f,
    6.906723380e-1f, 6.913796663e-1f, 6.920862794e-1f, 6.927921176e-1f, 6.934972405e-1f, 6.942016482e-1f, 6.949053407e-1f, 6.956083775e-1f,
    6.963106394e-1f, 6.970121861e-1f, 6.977130771e-1f, 6.984132528e-1f, 6.991127133e-1f, 6.998114586e-1f, 7.005095482e-1f, 7.012069225e-1f,
    7.019035220e-1f, 7.025995255e-1f, 7.032948732e-1f, 7.039894462e-1f, 7.046833634e-1f, 7.053766251e-1f, 7.060692310e-1f, 7.067610621e-1f,
    7.074522972e-1f, 7.081428766e-1f, 7.088326812e-1f, 7.095218897e-1f, 7.102103829e-1f, 7.108982801e-1f, 7.115854621e-1f, 7.122719884e-1f,
    7.129578590e-1f, 7.136430740e-1f, 7.143275738e-1f, 7.150115371e-1f, 7.156947255e-1f, 7.163773179e-1f, 7.170593143e-1f, 7.177405357e-1f,
    7.184212208e-1f, 7.191011906e-1f, 7.197805643e-1f, 7.204592824e-1f, 7.211373448e-1f, 7.218148112e-1f, 7.224916220e-1f, 7.231678367e-1f,
    7.238433361e-1f, 7.245182395e-1f, 7.251924872e-1f, 7.258661985e-1f, 7.265391946e-1f, 7.272116542e-1f, 7.278833985e-1f, 7.285546064e-1f,
    7.292250991e-1f, 7.298951149e-1f, 7.305643559e-1f, 7.312331200e-1f, 7.319011688e-1f, 7.325687408e-1f, 7.332355380e-1f, 7.339018583e-1f,
    7.345675230e-1f, 7.352325320e-1f, 7.358970642e-1f, 7.365608811e-1f, 7.372242212e-1f, 7.378868461e-1f, 7.385489941e-1f, 7.392104268e-1f,
    7.398713827e-1f, 7.405316234e-1f, 7.411913276e-1f, 7.418504953e-1f, 7.425090075e-1f, 7.431669831e-1f, 7.438243628e-1f, 7.444811463e-1f,
    7.451373935e-1f, 7.457930446e-1f, 7.464480400e-1f, 7.471026182e-1f, 7.477564812e-1f, 7.484098077e-1f, 7.490626574e-1f, 7.497148514e-1f,
    7.503664494e-1f, 7.510175705e-1f, 7.516680360e-1f, 7.523179650e-1f, 7.529674172e-1f, 7.536162138e-1f, 7.542644739e-1f, 7.549122572e-1f,
    7.555593848e-1f, 7.562059760e-1f, 7.568520904e-1f, 7.574975491e-1f, 7.581424713e-1f, 7.587868571e-1f, 7.594307661e-1f, 7.600740790e-1f,
    7.607168555e-1f, 7.613590956e-1f, 7.620007992e-1f, 7.626419067e-1f, 7.632824779e-1f, 7.639226317e-1f, 7.645621300e-1f, 7.652010918e-1f,
    7.658395767e-1f, 7.664775252e-1f, 7.671149373e-1f, 7.677518129e-1f, 7.683881521e-1f, 7.690239549e-1f, 7.696592808e-1f, 7.702940106e-1f,
    7.709282637e-1f, 7.715619802e-1f, 7.721951604e-1f, 7.728279233e-1f, 7.734600902e-1f, 7.740917206e-1f, 7.747228742e-1f, 7.753534913e-1f,
    7.759835720e-1f, 7.766132355e-1f, 7.772423029e-1f, 7.778708935e-1f, 7.784989476e-1f, 7.791265249e-1f, 7.797535658e-1f, 7.803801298e-1f,
    7.810062170e-1f, 7.816317677e-1f, 7.822568417e-1f, 7.828813791e-1f, 7.835054398e-1f, 7.841289639e-1f, 7.847520113e-1f, 7.853745818e-1f,
    7.859966755e-1f, 7.866182923e-1f, 7.872394323e-1f, 7.878599763e-1f, 7.884801030e-1f, 7.890997529e-1f, 7.897188663e-1f, 7.903375626e-1f,
    7.909557223e-1f, 7.915734053e-1f, 7.921906114e-1f, 7.928073406e-1f, 7.934235930e-1f, 7.940393686e-1f, 7.946546674e-1f, 7.952694893e-1f,
    7.958838344e-1f, 7.964977026e-1f, 7.971111536e-1f, 7.977240682e-1f, 7.983365059e-1f, 7.989485264e-1f, 7.995600104e-1f, 8.001710773e-1f,
    8.007816672e-1f, 8.013917804e-1f, 8.020014167e-1f, 8.026106358e-1f, 8.032193780e-1f, 8.038276434e-1f, 8.044354320e-1f, 8.050428033e-1f,
    8.056496382e-1f, 8.062560558e-1f, 8.068620563e-1f, 8.074675798e-1f, 8.080726266e-1f, 8.086772561e-1f, 8.092814088e-1f, 8.098851442e-1f,
    8.104884028e-1f, 8.110912442e-1f, 8.116936088e-1f, 8.122955561e-1f, 8.128970265e-1f, 8.134980798e-1f, 8.140986562e-1f, 8.146988153e-1f,
    8.152984977e-1f, 8.158977032e-1f, 8.164965510e-1f, 8.170949221e-1f, 8.176928759e-1f, 8.182904124e-1f, 8.188874722e-1f, 8.194841743e-1f,
    8.200803399e-1f, 8.206761479e-1f, 8.212714195e-1f, 8.218663335e-1f, 8.224608302e-1f, 8.230549097e-1f, 8.236485124e-1f, 8.242416978e-1f,
    8.248344660e-1f, 8.254268169e-1f, 8.260186911e-1f, 8.266102076e-1f, 8.272013068e-1f, 8.277919292e-1f, 8.283821940e-1f, 8.289719820e-1f,
    8.295613527e-1f, 8.301503062e-1f, 8.307388425e-1f, 8.313270211e-1f, 8.319147229e-1f, 8.325020671e-1f, 8.330888748e-1f, 8.336753845e-1f,
    8.342614770e-1f, 8.348471522e-1f, 8.354323506e-1f, 8.360171914e-1f, 8.366016150e-1f, 8.371856213e-1f, 8.377692699e-1f, 8.383523822e-1f,
    8.389351964e-1f, 8.395175934e-1f, 8.400996327e-1f, 8.406811953e-1f, 8.412623405e-1f, 8.418431282e-1f, 8.424235582e-1f, 8.430035710e-1f,
    8.435831070e-1f, 8.441622853e-1f, 8.447411060e-1f, 8.453195095e-1f, 8.458974361e-1f, 8.464750648e-1f, 8.470522761e-1f, 8.476290703e-1f,
    8.482055068e-1f, 8.487815261e-1f, 8.493571877e-1f, 8.499324322e-1f, 8.505073190e-1f, 8.510817885e-1f, 8.516558409e-1f, 8.522295356e-1f,
    8.528028727e-1f, 8.533757925e-1f, 8.539482951e-1f, 8.545204997e-1f, 8.550922871e-1f, 8.556636572e-1f, 8.562346697e-1f, 8.568053246e-1f,
    8.573755622e-1f, 8.579454422e-1f, 8.585149646e-1f, 8.590840101e-1f, 8.596528172e-1f, 8.602212071e-1f, 8.607891202e-1f, 8.613567948e-1f,
    8.619240522e-1f, 8.624908924e-1f, 8.630573750e-1f, 8.636234999e-1f, 8.641892672e-1f, 8.647546768e-1f, 8.653196096e-1f, 8.658843040e-1f,
    8.664485812e-1f, 8.670124412e-1f, 8.675760627e-1f, 8.681392670e-1f, 8.687019944e-1f, 8.692644835e-1f, 8.698265553e-1f, 8.703882694e-1f,
    8.709496856e-1f, 8.715106249e-1f, 8.720712662e-1f, 8.726315498e-1f, 8.731914759e-1f, 8.737510443e-1f, 8.743101954e-1f, 8.748691082e-1f,
    8.754275441e-1f, 8.759856820e-1f, 8.765434623e-1f, 8.771008849e-1f, 8.776579499e-1f, 8.782146573e-1f, 8.787710667e-1f, 8.793269992e-1f,
    8.798826933e-1f, 8.804379702e-1f, 8.809929490e-1f, 8.815475106e-1f, 8.821018338e-1f, 8.826556802e-1f, 8.832092881e-1f, 8.837625384e-1f,
    8.843153715e-1f, 8.848679066e-1f, 8.854200840e-1f, 8.859719634e-1f, 8.865234256e-1f, 8.870745897e-1f, 8.876253366e-1f, 8.881758451e-1f,
    8.887259364e-1f, 8.892757297e-1f, 8.898251653e-1f, 8.903743029e-1f, 8.909230232e-1f, 8.914715052e-1f, 8.920195699e-1f, 8.925673366e-1f,
    8.931147456e-1f, 8.936618567e-1f, 8.942085505e-1f, 8.947550058e-1f, 8.953011036e-1f, 8.958468437e-1f, 8.963922262e-1f, 8.969373703e-1f,
    8.974820971e-1f, 8.980264664e-1f, 8.985705972e-1f, 8.991143703e-1f, 8.996578455e-1f, 9.002009034e-1f, 9.007437229e-1f, 9.012861252e-1f,
    9.018282890e-1f, 9.023700953e-1f, 9.029115438e-1f, 9.034526944e-1f, 9.039934874e-1f, 9.045340419e-1f, 9.050741792e-1f, 9.056140780e-1f,
    9.061536193e-1f, 9.066928029e-1f, 9.072317481e-1f, 9.077702761e-1f, 9.083085656e-1f, 9.088464975e-1f, 9.093840718e-1f, 9.099214077e-1f,
    9.104583859e-1f, 9.109950662e-1f, 9.115314484e-1f, 9.120674133e-1f, 9.126031995e-1f, 9.131385684e-1f, 9.136736989e-1f, 9.142084718e-1f,
    9.147428870e-1f, 9.152771235e-1f, 9.158109426e-1f, 9.163445234e-1f, 9.168776870e-1f, 9.174106121e-1f, 9.179432392e-1f, 9.184755087e-1f,
    9.190074801e-1f, 9.195392132e-1f, 9.200705290e-1f, 9.206016064e-1f, 9.211323857e-1f, 9.216628075e-1f, 9.221929312e-1f, 9.227228165e-1f,
    9.232523441e-1f, 9.237815738e-1f, 9.243105650e-1f, 9.248391390e-1f, 9.253674746e-1f, 9.258955121e-1f, 9.264232516e-1f, 9.269506335e-1f,
    9.274777770e-1f, 9.280046225e-1f, 9.285311103e-1f, 9.290574193e-1f, 9.295833111e-1f, 9.301089048e-1f, 9.306343198e-1f, 9.311593175e-1f,
    9.316840768e-1f, 9.322085381e-1f, 9.327327013e-1f, 9.332565069e-1f, 9.337800741e-1f, 9.343034029e-1f, 9.348263741e-1f, 9.353489876e-1f,
    9.358714819e-1f, 9.363935590e-1f, 9.369153380e-1f, 9.374368191e-1f, 9.379581213e-1f, 9.384790659e-1f, 9.389997125e-1f, 9.395200610e-1f,
    9.400401711e-1f, 9.405599236e-1f, 9.410794377e-1f, 9.415985942e-1f, 9.421175718e-1f, 9.426362514e-1f, 9.431545734e-1f, 9.436726570e-1f,
    9.441904426e-1f, 9.447079301e-1f, 9.452251792e-1f, 9.457420707e-1f, 9.462587833e-1f, 9.467751384e-1f, 9.472912550e-1f, 9.478070140e-1f,
    9.483225942e-1f, 9.488378763e-1f, 9.493528008e-1f, 9.498674870e-1f, 9.503818750e-1f, 9.508960843e-1f, 9.514099360e-1f, 9.519234896e-1f,
    9.524368048e-1f, 9.529498219e-1f, 9.534626007e-1f, 9.539750814e-1f, 9.544872642e-1f, 9.549991488e-1f, 9.555107951e-1f, 9.560222626e-1f,
    9.565333128e-1f, 9.570441842e-1f, 9.575546980e-1f, 9.580649734e-1f, 9.585750699e-1f, 9.590848088e-1f, 9.595942497e-1f, 9.601034522e-1f,
    9.606123567e-1f, 9.611210227e-1f, 9.616294503e-1f, 9.621375799e-1f, 9.626454115e-1f, 9.631530046e-1f, 9.636602998e-1f, 9.641673565e-1f,
    9.646742344e-1f, 9.651807547e-1f, 9.656869769e-1f, 9.661929607e-1f, 9.666987062e-1f, 9.672041535e-1f, 9.677093029e-1f, 9.682143331e-1f,
    9.687190056e-1f, 9.692233801e-1f, 9.697275162e-1f, 9.702314138e-1f, 9.707350135e-1f, 9.712383747e-1f, 9.717414379e-1f, 9.722443819e-1f,
    9.727469087e-1f, 9.732492566e-1f, 9.737513065e-1f, 9.742531180e-1f, 9.747546315e-1f, 9.752559066e-1f, 9.757569432e-1f, 9.762577415e-1f,
    9.767583013e-1f, 9.772585630e-1f, 9.777585268e-1f, 9.782582521e-1f, 9.787577987e-1f, 9.792569876e-1f, 9.797559977e-1f, 9.802547097e-1f,
    9.807531834e-1f, 9.812514186e-1f, 9.817493558e-1f, 9.822471142e-1f, 9.827445745e-1f, 9.832417965e-1f, 9.837387800e-1f, 9.842354655e-1f,
    9.847319126e-1f, 9.852281213e-1f, 9.857240915e-1f, 9.862198234e-1f, 9.867152572e-1f, 9.872104526e-1f, 9.877054691e-1f, 9.882001877e-1f,
    9.886946082e-1f, 9.891888499e-1f, 9.896827936e-1f, 9.901766181e-1f, 9.906700850e-1f, 9.911633134e-1f, 9.916563034e-1f, 9.921490550e-1f,
    9.926415682e-1f, 9.931338429e-1f, 9.936258197e-1f, 9.941176176e-1f, 9.946091175e-1f, 9.951004386e-1f, 9.955914617e-1f, 9.960822463e-1f,
    9.965727925e-1f, 9.970631599e-1f, 9.975532293e-1f, 9.980430603e-1f, 9.985326529e-1f, 9.990220070e-1f, 9.995111227e-1f, 1.000000000e+0f
};
static void stereo_state_reset(cp100fx_chorus_instance_t *s)
{
    s->sw.mix=0.f;
    memset(&s->state,0,sizeof s->state);s->state.ramp=1.f;s->state.held_mod=.5f;
}
static void stereo_state_init(cp100fx_chorus_instance_t *s)
{
    memset(s,0,sizeof *s);
    const fx_u8 defaults[6]={32,48,48,32,0,0};
    (void)legacy_chorus_set(&s->c,4,0);for(unsigned i=0;i<6;i++)(void)legacy_chorus_set(&s->c,i,defaults[i]);s->c.enabled=1;
    stereo_state_reset(s);
}
static void stereo_state_get_controls(const cp100fx_chorus_instance_t *s, cp100fx_chorus_controls_t *c)
{
    *c = s->c;
}

static int prepare_controls(cp100fx_chorus_controls_t *c, unsigned p, unsigned v)
{
    return v <= 127u && legacy_chorus_set(c,p,(fx_u8)v);
}

static void stereo_state_apply(cp100fx_chorus_instance_t *s, const cp100fx_chorus_controls_t *c)
{
    s->c = *c;
}


/* Keep the Pass 2 call boundaries for triple-tap modes until target
 * float32 hash parity has been re-established. */
static int stereo_triple_process(cp100fx_chorus_instance_t *s,fx_block b)
{
    if(!fx_valid_block(b))return -1;
    if(!fx_switch_active(&s->sw))return 0;
    /* The callback latches enable once per block. A settled unity
     * ramp cannot change until the next block; keep the exact mix expression. */
    if (s->sw.enabled && s->sw.mix == 1.f) {
        for(unsigned i=0;i<b.frames;i++){
            float l=b.left[i],r=b.right[i],a=l,z=r,g;
            float mono=.5f*l+.5f*r;
            legacy_chorus_pair y=legacy_chorus_tick(&s->state,&s->c,(legacy_chorus_pair){mono,mono},0,0,0,window);
            a=y.a+s->c.dry*(l-mono);z=y.b+s->c.dry*(r-mono);
            g = 1.f;
            b.left[i]=fx_mix(l,a,g);b.right[i]=fx_mix(r,z,g);
        }
        return 1;
    }
    for(unsigned i=0;i<b.frames;i++){
        float l=b.left[i],r=b.right[i],a=l,z=r,g;
        if(!fx_switch_active(&s->sw))break;
        float mono=.5f*l+.5f*r;
        legacy_chorus_pair y=legacy_chorus_tick(&s->state,&s->c,(legacy_chorus_pair){mono,mono},0,0,0,window);
        a=y.a+s->c.dry*(l-mono);z=y.b+s->c.dry*(r-mono);
        g=fx_switch_tick(&s->sw);
        b.left[i]=fx_mix(l,a,g);b.right[i]=fx_mix(r,z,g);
    }
    return 1;
}


#if CP100FX_CHORUS_TRIPLE_PROBE
static int stereo_triple_block(cp100fx_chorus_instance_t *s,fx_block b)
{
    if(!fx_valid_block(b))return -1;
    if(!fx_switch_active(&s->sw))return 0;
    const int invert=s->c.type==4u,enabled=s->c.enabled;
    const int unity=s->sw.enabled&&s->sw.mix==1.f;
    for(unsigned i=0u;i<b.frames;++i){
        if(!unity&&!fx_switch_active(&s->sw))break;
        float l=b.left[i],r=b.right[i],mono=.5f*l+.5f*r;
        float wet=triple_block_sample(&s->state,&s->c,mono);
        float a=mono,z=mono;
        if(enabled){
            float dry=mono*s->c.dry;
            a=dry+((invert?-wet:wet)*s->c.wet)*s->state.ramp;
            z=dry+(wet*s->c.wet)*s->state.ramp;
        }
        hot_chorus_advance(&s->state,&s->c);
        a=a+s->c.dry*(l-mono);z=z+s->c.dry*(r-mono);
        float g=unity?1.f:fx_switch_tick(&s->sw);
        b.left[i]=fx_mix(l,a,g);b.right[i]=fx_mix(r,z,g);
    }
    return 1;
}
#endif
static int stereo_state_process(cp100fx_chorus_instance_t *s,fx_block b)
{
    if(s->c.type==3u||s->c.type==4u){
#if CP100FX_CHORUS_TRIPLE_PROBE
        if(s->bench_triple==2u)return stereo_triple_block(s,b);
        if(!s->bench_triple)
#endif
            return stereo_triple_process(s,b);
    }
    if(!fx_valid_block(b))return -1;
    if(!fx_switch_active(&s->sw))return 0;
    /* The callback latches enable once per block. A settled unity
     * ramp cannot change until the next block; keep the exact mix expression. */
    if (s->sw.enabled && s->sw.mix == 1.f) {
        for(unsigned i=0;i<b.frames;i++){
            float l=b.left[i],r=b.right[i],a=l,z=r,g;
            float mono=.5f*l+.5f*r;
            legacy_chorus_pair y=hot_legacy_chorus_tick(&s->state,&s->c,(legacy_chorus_pair){mono,mono},window);
            a=y.a+s->c.dry*(l-mono);z=y.b+s->c.dry*(r-mono);
            g = 1.f;
            b.left[i]=fx_mix(l,a,g);b.right[i]=fx_mix(r,z,g);
        }
        return 1;
    }
    for(unsigned i=0;i<b.frames;i++){
        float l=b.left[i],r=b.right[i],a=l,z=r,g;
        if(!fx_switch_active(&s->sw))break;
        float mono=.5f*l+.5f*r;
        legacy_chorus_pair y=hot_legacy_chorus_tick(&s->state,&s->c,(legacy_chorus_pair){mono,mono},window);
        a=y.a+s->c.dry*(l-mono);z=y.b+s->c.dry*(r-mono);
        g=fx_switch_tick(&s->sw);
        b.left[i]=fx_mix(l,a,g);b.right[i]=fx_mix(r,z,g);
    }
    return 1;
}

static void mono_state_reset(cp100fx_chorus_mono_instance_t *s)
{
    stereo_state_reset(s);
}

static void mono_state_init(cp100fx_chorus_mono_instance_t *s)
{
    stereo_state_init(s);
}

static void mono_state_get_controls(const cp100fx_chorus_mono_instance_t *s, cp100fx_chorus_controls_t *c)
{
    stereo_state_get_controls(s,c);
}

static void mono_state_apply(cp100fx_chorus_mono_instance_t *s, const cp100fx_chorus_controls_t *c)
{
    stereo_state_apply(s,c);
}


/* Keep the Pass 2 call boundaries for triple-tap modes until target
 * float32 hash parity has been re-established. */
static int mono_triple_process(cp100fx_chorus_mono_instance_t *s, float *left, unsigned frames)
{
    if (!left || !frames) return -1;
    if (!fx_switch_active(&s->sw)) return 0;
    /* The callback latches enable once per block. A settled unity
     * ramp cannot change until the next block; keep the exact mix expression. */
    if (s->sw.enabled && s->sw.mix == 1.f) {
        for (unsigned i=0u;i<frames;++i) {
            float l=left[i], wet, g;
            wet = legacy_chorus_tick_mono(&s->state,&s->c,l,0,0,0,window);
            g = 1.f;
            left[i] = fx_mix(l,wet,g);
        }
        return 1;
    }
    for (unsigned i=0u;i<frames;++i) {
        float l=left[i], wet, g;
        if (!fx_switch_active(&s->sw)) break;
        wet = legacy_chorus_tick_mono(&s->state,&s->c,l,0,0,0,window);
        g = fx_switch_tick(&s->sw);
        left[i] = fx_mix(l,wet,g);
    }
    return 1;
}


#if CP100FX_CHORUS_TRIPLE_PROBE
static int mono_triple_block(cp100fx_chorus_mono_instance_t *s,float *left,unsigned frames)
{
    if(!left||!frames)return -1;
    if(!fx_switch_active(&s->sw))return 0;
    const int invert=s->c.type==4u,enabled=s->c.enabled;
    const int unity=s->sw.enabled&&s->sw.mix==1.f;
    for(unsigned i=0u;i<frames;++i){
        if(!unity&&!fx_switch_active(&s->sw))break;
        float l=left[i],wet=triple_block_sample(&s->state,&s->c,l);
        float y=enabled?l*s->c.dry+((invert?-wet:wet)*s->c.wet)*s->state.ramp:l;
        hot_chorus_advance(&s->state,&s->c);
        left[i]=fx_mix(l,y,unity?1.f:fx_switch_tick(&s->sw));
    }
    return 1;
}
#endif
static int mono_state_process(cp100fx_chorus_mono_instance_t *s, float *left, unsigned frames)
{
    if(s->c.type==3u||s->c.type==4u){
#if CP100FX_CHORUS_TRIPLE_PROBE
        if(s->bench_triple==2u)return mono_triple_block(s,left,frames);
        if(!s->bench_triple)
#endif
            return mono_triple_process(s,left,frames);
    }
    if (!left || !frames) return -1;
    if (!fx_switch_active(&s->sw)) return 0;
    /* The callback latches enable once per block. A settled unity
     * ramp cannot change until the next block; keep the exact mix expression. */
    if (s->sw.enabled && s->sw.mix == 1.f) {
        for (unsigned i=0u;i<frames;++i) {
            float l=left[i], wet, g;
            wet = hot_legacy_chorus_tick_mono(&s->state,&s->c,l,window);
            g = 1.f;
            left[i] = fx_mix(l,wet,g);
        }
        return 1;
    }
    for (unsigned i=0u;i<frames;++i) {
        float l=left[i], wet, g;
        if (!fx_switch_active(&s->sw)) break;
        wet = hot_legacy_chorus_tick_mono(&s->state,&s->c,l,window);
        g = fx_switch_tick(&s->sw);
        left[i] = fx_mix(l,wet,g);
    }
    return 1;
}

/* Native callbacks: control publication, bypass and unchanged-block fault handling. */
static int stereo_init(void *storage)
{
    cp100fx_chorus_instance_t *ctx = (cp100fx_chorus_instance_t *)storage;
    cp100fx_chorus_controls_t initial;
    stereo_state_init(ctx);
    stereo_state_get_controls(ctx,&initial);
    ctx->snapshots[0] = initial;
    ctx->snapshots[1] = initial;
    ctx->generation = ctx->applied = ctx->enabled = ctx->fault = 0u;
    ctx->initialized = 1u;
    return 1;
}

static int stereo_reset(void *storage)
{
    cp100fx_chorus_instance_t *ctx = (cp100fx_chorus_instance_t *)storage;
    if (!ctx->initialized) return 0;
    stereo_state_reset(ctx);
    ctx->fault = 0u;
    return 1;
}

static int stereo_needs_process(const void *storage)
{
    const cp100fx_chorus_instance_t *ctx = (const cp100fx_chorus_instance_t *)storage;
    return ctx->initialized && !ctx->fault &&
           (ctx->enabled || ctx->sw.mix > 0.f);
}

static int stereo_parameter(void *storage, unsigned int id, unsigned int value)
{
    cp100fx_chorus_instance_t *ctx = (cp100fx_chorus_instance_t *)storage;
    unsigned int local, next;
    cp100fx_chorus_controls_t prepared;
    if (!ctx->initialized) return 0;

    if (id == CP100FX_DSP_PARAM_ENABLE) {
        /* A faulted effect is already idle; allow explicit disable so
         * its slot can retire and reclaim storage, never re-enable it. */
        if (value > 1u || (value && ctx->fault)) return 0;
        ctx->enabled = value;
        return 1;
    }

    if (ctx->fault) return 0;
    if (id >= CP100FX_DSP_PARAM_FX_BASE && id < CP100FX_DSP_PARAM_FX_BASE + 32u)
        local = id - CP100FX_DSP_PARAM_FX_BASE;
    else if (id == CP100FX_DSP_PARAM_FX_TIME_MS) local = FX_TIME_MS;
    else if (id == CP100FX_DSP_PARAM_FX_FREQUENCY_HZ) local = FX_FREQUENCY_HZ;
    else return 0;

    next = ctx->generation + 1u;
    prepared = ctx->snapshots[ctx->generation & 1u];
    if (!prepare_controls(&prepared,local,value)) return 0;

    ctx->snapshots[next & 1u] = prepared;
    ctx->generation = next; /* publish last; slot writes are volatile */
    return 1;
}

static int stereo_process(void *storage, cp100fx_dsp_block_t *block)
{
    cp100fx_chorus_instance_t *ctx = (cp100fx_chorus_instance_t *)storage;
    unsigned int i, current;
    int result;
    float left[CP100FX_AUDIO_BLOCK_FRAMES];
    float right[CP100FX_AUDIO_BLOCK_FRAMES];


    if (!stereo_needs_process(ctx)) return 0;
    if (!block || !block->left ||
        !block->right || block->left == block->right ||

        !block->frames || block->frames > CP100FX_AUDIO_BLOCK_FRAMES) {
        ctx->fault = 1u;
        return -1;
    }

    current = ctx->generation;
    if (current != ctx->applied) {
        cp100fx_chorus_controls_t controls = ctx->snapshots[current & 1u];
        stereo_state_apply(ctx,&controls);
        ctx->applied = current;
    }
    ctx->sw.enabled = ctx->enabled;

    for (i = 0u; i < block->frames; ++i) {
        left[i] = block->left[i];
        right[i] = block->right[i];

    }

    {
        fx_block work = {left,right,block->frames};
        result = stereo_state_process(ctx,work);
    }

    if (result < 0) { ctx->fault = 1u; return -1; }
    if (!result) return 0;

    for (i = 0u; i < block->frames; ++i) {
        if (!(left[i] >= -FLT_MAX && left[i] <= FLT_MAX
              && right[i] >= -FLT_MAX && right[i] <= FLT_MAX

              )) {
            ctx->fault = 1u;
            return -1;
        }
    }

    for (i = 0u; i < block->frames; ++i) {
        block->left[i] = left[i];
        block->right[i] = right[i];

    }
    return 1;
}

/* Separate compiled callbacks and context sizes; mono scratch is one plane. */
const cp100fx_dsp_ops_t cp100fx_chorus_stereo = {
    CP100FX_FX_TYPE_CHORUS, CP100FX_DSP_STEREO, sizeof(cp100fx_chorus_instance_t),
    stereo_init, stereo_reset, stereo_needs_process, stereo_process, stereo_parameter, 0
};

static int mono_init(void *storage)
{
    cp100fx_chorus_mono_instance_t *ctx = (cp100fx_chorus_mono_instance_t *)storage;
    cp100fx_chorus_controls_t initial;
    mono_state_init(ctx);
    mono_state_get_controls(ctx,&initial);
    ctx->snapshots[0] = initial;
    ctx->snapshots[1] = initial;
    ctx->generation = ctx->applied = ctx->enabled = ctx->fault = 0u;
    ctx->initialized = 1u;
    return 1;
}

static int mono_reset(void *storage)
{
    cp100fx_chorus_mono_instance_t *ctx = (cp100fx_chorus_mono_instance_t *)storage;
    if (!ctx->initialized) return 0;
    mono_state_reset(ctx);
    ctx->fault = 0u;
    return 1;
}

static int mono_needs_process(const void *storage)
{
    const cp100fx_chorus_mono_instance_t *ctx = (const cp100fx_chorus_mono_instance_t *)storage;
    return ctx->initialized && !ctx->fault &&
           (ctx->enabled || ctx->sw.mix > 0.f);
}

static int mono_parameter(void *storage, unsigned int id, unsigned int value)
{
    cp100fx_chorus_mono_instance_t *ctx = (cp100fx_chorus_mono_instance_t *)storage;
    unsigned int local, next;
    cp100fx_chorus_controls_t prepared;
    if (!ctx->initialized) return 0;

    if (id == CP100FX_DSP_PARAM_ENABLE) {
        /* A faulted effect is already idle; allow explicit disable so
         * its slot can retire and reclaim storage, never re-enable it. */
        if (value > 1u || (value && ctx->fault)) return 0;
        ctx->enabled = value;
        return 1;
    }

    if (ctx->fault) return 0;
    if (id >= CP100FX_DSP_PARAM_FX_BASE && id < CP100FX_DSP_PARAM_FX_BASE + 32u)
        local = id - CP100FX_DSP_PARAM_FX_BASE;
    else if (id == CP100FX_DSP_PARAM_FX_TIME_MS) local = FX_TIME_MS;
    else if (id == CP100FX_DSP_PARAM_FX_FREQUENCY_HZ) local = FX_FREQUENCY_HZ;
    else return 0;

    next = ctx->generation + 1u;
    prepared = ctx->snapshots[ctx->generation & 1u];
    if (!prepare_controls(&prepared,local,value)) return 0;

    ctx->snapshots[next & 1u] = prepared;
    ctx->generation = next; /* publish last; slot writes are volatile */
    return 1;
}

static int mono_process(void *storage, cp100fx_dsp_block_t *block)
{
    cp100fx_chorus_mono_instance_t *ctx = (cp100fx_chorus_mono_instance_t *)storage;
    unsigned int i, current;
    int result;
    float left[CP100FX_AUDIO_BLOCK_FRAMES];


    if (!mono_needs_process(ctx)) return 0;
    if (!block || !block->left ||
        block->right ||

        !block->frames || block->frames > CP100FX_AUDIO_BLOCK_FRAMES) {
        ctx->fault = 1u;
        return -1;
    }

    current = ctx->generation;
    if (current != ctx->applied) {
        cp100fx_chorus_controls_t controls = ctx->snapshots[current & 1u];
        mono_state_apply(ctx,&controls);
        ctx->applied = current;
    }
    ctx->sw.enabled = ctx->enabled;

    for (i = 0u; i < block->frames; ++i) {
        left[i] = block->left[i];

    }

    result = mono_state_process(ctx,left,block->frames);

    if (result < 0) { ctx->fault = 1u; return -1; }
    if (!result) return 0;

    for (i = 0u; i < block->frames; ++i) {
        if (!(left[i] >= -FLT_MAX && left[i] <= FLT_MAX

              )) {
            ctx->fault = 1u;
            return -1;
        }
    }

    for (i = 0u; i < block->frames; ++i) {
        block->left[i] = left[i];

    }
    return 1;
}

/* Separate compiled callbacks and context sizes; mono scratch is one plane. */
const cp100fx_dsp_ops_t cp100fx_chorus_mono = {
    CP100FX_FX_TYPE_CHORUS, CP100FX_DSP_MONO, sizeof(cp100fx_chorus_mono_instance_t),
    mono_init, mono_reset, mono_needs_process, mono_process, mono_parameter, 0
};


#if CP100FX_CHORUS_TRIPLE_PROBE
static int stereo_probe_init(void *storage)
{
    int ok=stereo_init(storage);
    if(ok)((cp100fx_chorus_instance_t *)storage)->bench_triple=1u;
    return ok;
}
static int mono_probe_init(void *storage)
{
    int ok=mono_init(storage);
    if(ok)((cp100fx_chorus_mono_instance_t *)storage)->bench_triple=1u;
    return ok;
}
static int stereo_block_init(void *storage)
{
    int ok=stereo_init(storage);
    if(ok)((cp100fx_chorus_instance_t *)storage)->bench_triple=2u;
    return ok;
}
static int mono_block_init(void *storage)
{
    int ok=mono_init(storage);
    if(ok)((cp100fx_chorus_mono_instance_t *)storage)->bench_triple=2u;
    return ok;
}
const cp100fx_dsp_ops_t cp100fx_chorus_block_stereo={
    CP100FX_FX_TYPE_CHORUS,CP100FX_DSP_STEREO,sizeof(cp100fx_chorus_instance_t),
    stereo_block_init,stereo_reset,stereo_needs_process,stereo_process,stereo_parameter,0
};
const cp100fx_dsp_ops_t cp100fx_chorus_block_mono={
    CP100FX_FX_TYPE_CHORUS,CP100FX_DSP_MONO,sizeof(cp100fx_chorus_mono_instance_t),
    mono_block_init,mono_reset,mono_needs_process,mono_process,mono_parameter,0
};
const cp100fx_dsp_ops_t cp100fx_chorus_probe_stereo={
    CP100FX_FX_TYPE_CHORUS,CP100FX_DSP_STEREO,sizeof(cp100fx_chorus_instance_t),
    stereo_probe_init,stereo_reset,stereo_needs_process,stereo_process,stereo_parameter,0
};
const cp100fx_dsp_ops_t cp100fx_chorus_probe_mono={
    CP100FX_FX_TYPE_CHORUS,CP100FX_DSP_MONO,sizeof(cp100fx_chorus_mono_instance_t),
    mono_probe_init,mono_reset,mono_needs_process,mono_process,mono_parameter,0
};
#endif
