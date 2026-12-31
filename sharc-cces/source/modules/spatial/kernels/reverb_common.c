/* Split from dev aab5389 legacy_reverb.c; arithmetic order retained. */
#include "reverb_common.h"
#include "legacy_dsp_utils.h"
float legacy_reverb_wet(uint8_t v) { return 0.1f*(v > 63u ? 1.0f : legacy_ctrl_square((float)v/63.0f)); }

float legacy_reverb_time_control(uint8_t v) { return sqrtf(legacy_ctrl_n(v)); }

float legacy_reverb_diffusion(uint8_t v) { return 0.7f*((127.0f-v)/127.0f); }

uint32_t legacy_reverb_predelay_control(uint8_t v) { return 129u*(uint32_t)v; }

/* Pre-rounded binary32 n/127, n=-128..140; nine significant decimal
 * digits preserve the original float values and avoid MSVC C2099 with
 * /fp:strict. Keep immutable; tests/test_reverb_fir.c checks all entries. */
const float reverb_k_table[269]={
    -1.00787401e+00f,-1.00000000e+00f,-9.92125988e-01f,-9.84251976e-01f,-9.76377964e-01f,-9.68503952e-01f,-9.60629940e-01f,-9.52755928e-01f,
    -9.44881916e-01f,-9.37007844e-01f,-9.29133832e-01f,-9.21259820e-01f,-9.13385808e-01f,-9.05511796e-01f,-8.97637784e-01f,-8.89763772e-01f,
    -8.81889760e-01f,-8.74015749e-01f,-8.66141737e-01f,-8.58267725e-01f,-8.50393713e-01f,-8.42519701e-01f,-8.34645689e-01f,-8.26771677e-01f,
    -8.18897665e-01f,-8.11023593e-01f,-8.03149581e-01f,-7.95275569e-01f,-7.87401557e-01f,-7.79527545e-01f,-7.71653533e-01f,-7.63779521e-01f,
    -7.55905509e-01f,-7.48031497e-01f,-7.40157485e-01f,-7.32283473e-01f,-7.24409461e-01f,-7.16535449e-01f,-7.08661437e-01f,-7.00787425e-01f,
    -6.92913413e-01f,-6.85039341e-01f,-6.77165329e-01f,-6.69291317e-01f,-6.61417305e-01f,-6.53543293e-01f,-6.45669281e-01f,-6.37795269e-01f,
    -6.29921257e-01f,-6.22047246e-01f,-6.14173234e-01f,-6.06299222e-01f,-5.98425210e-01f,-5.90551198e-01f,-5.82677186e-01f,-5.74803174e-01f,
    -5.66929162e-01f,-5.59055090e-01f,-5.51181078e-01f,-5.43307066e-01f,-5.35433054e-01f,-5.27559042e-01f,-5.19685030e-01f,-5.11811018e-01f,
    -5.03937006e-01f,-4.96062994e-01f,-4.88188982e-01f,-4.80314970e-01f,-4.72440958e-01f,-4.64566916e-01f,-4.56692904e-01f,-4.48818892e-01f,
    -4.40944880e-01f,-4.33070868e-01f,-4.25196856e-01f,-4.17322844e-01f,-4.09448832e-01f,-4.01574790e-01f,-3.93700778e-01f,-3.85826766e-01f,
    -3.77952754e-01f,-3.70078743e-01f,-3.62204731e-01f,-3.54330719e-01f,-3.46456707e-01f,-3.38582665e-01f,-3.30708653e-01f,-3.22834641e-01f,
    -3.14960629e-01f,-3.07086617e-01f,-2.99212605e-01f,-2.91338593e-01f,-2.83464581e-01f,-2.75590539e-01f,-2.67716527e-01f,-2.59842515e-01f,
    -2.51968503e-01f,-2.44094491e-01f,-2.36220479e-01f,-2.28346452e-01f,-2.20472440e-01f,-2.12598428e-01f,-2.04724416e-01f,-1.96850389e-01f,
    -1.88976377e-01f,-1.81102365e-01f,-1.73228353e-01f,-1.65354326e-01f,-1.57480314e-01f,-1.49606302e-01f,-1.41732290e-01f,-1.33858263e-01f,
    -1.25984251e-01f,-1.18110240e-01f,-1.10236220e-01f,-1.02362208e-01f,-9.44881886e-02f,-8.66141766e-02f,-7.87401572e-02f,-7.08661452e-02f,
    -6.29921257e-02f,-5.51181100e-02f,-4.72440943e-02f,-3.93700786e-02f,-3.14960629e-02f,-2.36220472e-02f,-1.57480314e-02f,-7.87401572e-03f,
    0.00000000e+00f,7.87401572e-03f,1.57480314e-02f,2.36220472e-02f,3.14960629e-02f,3.93700786e-02f,4.72440943e-02f,5.51181100e-02f,
    6.29921257e-02f,7.08661452e-02f,7.87401572e-02f,8.66141766e-02f,9.44881886e-02f,1.02362208e-01f,1.10236220e-01f,1.18110240e-01f,
    1.25984251e-01f,1.33858263e-01f,1.41732290e-01f,1.49606302e-01f,1.57480314e-01f,1.65354326e-01f,1.73228353e-01f,1.81102365e-01f,
    1.88976377e-01f,1.96850389e-01f,2.04724416e-01f,2.12598428e-01f,2.20472440e-01f,2.28346452e-01f,2.36220479e-01f,2.44094491e-01f,
    2.51968503e-01f,2.59842515e-01f,2.67716527e-01f,2.75590539e-01f,2.83464581e-01f,2.91338593e-01f,2.99212605e-01f,3.07086617e-01f,
    3.14960629e-01f,3.22834641e-01f,3.30708653e-01f,3.38582665e-01f,3.46456707e-01f,3.54330719e-01f,3.62204731e-01f,3.70078743e-01f,
    3.77952754e-01f,3.85826766e-01f,3.93700778e-01f,4.01574790e-01f,4.09448832e-01f,4.17322844e-01f,4.25196856e-01f,4.33070868e-01f,
    4.40944880e-01f,4.48818892e-01f,4.56692904e-01f,4.64566916e-01f,4.72440958e-01f,4.80314970e-01f,4.88188982e-01f,4.96062994e-01f,
    5.03937006e-01f,5.11811018e-01f,5.19685030e-01f,5.27559042e-01f,5.35433054e-01f,5.43307066e-01f,5.51181078e-01f,5.59055090e-01f,
    5.66929162e-01f,5.74803174e-01f,5.82677186e-01f,5.90551198e-01f,5.98425210e-01f,6.06299222e-01f,6.14173234e-01f,6.22047246e-01f,
    6.29921257e-01f,6.37795269e-01f,6.45669281e-01f,6.53543293e-01f,6.61417305e-01f,6.69291317e-01f,6.77165329e-01f,6.85039341e-01f,
    6.92913413e-01f,7.00787425e-01f,7.08661437e-01f,7.16535449e-01f,7.24409461e-01f,7.32283473e-01f,7.40157485e-01f,7.48031497e-01f,
    7.55905509e-01f,7.63779521e-01f,7.71653533e-01f,7.79527545e-01f,7.87401557e-01f,7.95275569e-01f,8.03149581e-01f,8.11023593e-01f,
    8.18897665e-01f,8.26771677e-01f,8.34645689e-01f,8.42519701e-01f,8.50393713e-01f,8.58267725e-01f,8.66141737e-01f,8.74015749e-01f,
    8.81889760e-01f,8.89763772e-01f,8.97637784e-01f,9.05511796e-01f,9.13385808e-01f,9.21259820e-01f,9.29133832e-01f,9.37007844e-01f,
    9.44881916e-01f,9.52755928e-01f,9.60629940e-01f,9.68503952e-01f,9.76377964e-01f,9.84251976e-01f,9.92125988e-01f,1.00000000e+00f,
    1.00787401e+00f,1.01574802e+00f,1.02362204e+00f,1.03149605e+00f,1.03937006e+00f,1.04724407e+00f,1.05511808e+00f,1.06299210e+00f,
    1.07086611e+00f,1.07874012e+00f,1.08661413e+00f,1.09448814e+00f,1.10236216e+00f,
};

unsigned legacy_rv_predelay_ticks(uint8_t v)
{ return 129u*v; }

float legacy_rv_pre_tick(legacy_rv_pre_state *s,float x,unsigned delay,float size_gain,float input_fade)
{
    s->ring[s->cursor]=x+x;
    float y=s->ring[(s->cursor+delay)&16383u]*size_gain;
    s->cursor=(s->cursor-1u)&16383u;
    return y*input_fade;
}

float legacy_rv_n(unsigned v){return (float)v/127.0f;}

unsigned legacy_rvd_size_word(unsigned v){return (unsigned)(24+80*sqrtf(legacy_rv_n(v)));}

float legacy_rvd_scale(unsigned size_word)
{
    float p=((float)size_word-64.0f)/64.0f;if(p>0)p*=2;
    return powf(10.0f,p);
}


/* Identical oldest-to-newest accumulation, no mask per FIR tap. */
float reverb_fir_tick(legacy_time_fir *s,float x)
{
    s->ring[s->cursor]=x;s->cursor=(s->cursor+1u)&63u;
    float a=0.f;unsigned j=0;
    for(unsigned i=s->cursor;i<64u;i++)a+=legacy_time_fir_coeff[j++]*s->ring[i];
    for(unsigned i=0;i<s->cursor;i++)a+=legacy_time_fir_coeff[j++]*s->ring[i];
    return a;
}
/* 31 mirrored coefficient pairs plus two unpaired taps, h[0],h[32]. */
float reverb_fir_folded_tick(legacy_time_fir *s,float x)
{
    s->ring[s->cursor]=x;s->cursor=(s->cursor+1u)&63u;
    unsigned j=s->cursor;
    float a=legacy_time_fir_coeff[0]*s->ring[j];
    for(unsigned i=1;i<32u;i++)
        a+=legacy_time_fir_coeff[i]*(s->ring[(j+i)&63u]+s->ring[(j+64u-i)&63u]);
    return a+legacy_time_fir_coeff[32]*s->ring[(j+32u)&63u];
}
static float reverb_return_one(legacy_time_return_channel *s,const legacy_time_return *c,float x)
{
    x=legacy_first_order_tick(&s->hp,c->hp,x);
    x=legacy_first_order_tick(&s->lp,c->lp,x);
    return reverb_fir_tick(&s->fir,x);
}
legacy_rv_pair reverb_return_tick(legacy_time_return *s,legacy_rv_pair x)
{
    legacy_rv_pair y;
    y.a=reverb_return_one(&s->a,s,x.a);
    y.b=reverb_return_one(&s->b,s,x.b);
    return y;
}
