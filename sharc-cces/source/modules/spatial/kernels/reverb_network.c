/* Split from dev aab5389 legacy_reverb.c; arithmetic order retained. */
#include "reverb_network.h"
#include "legacy_dsp_utils.h"
int legacy_rv_setup(legacy_rv_layout *p,unsigned type,float scale)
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
    if(type<1||type>6||type==4||!(scale>=0.3f&&scale<=6.0f)) return 0;
    *p=(legacy_rv_layout){0};p->type=type;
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

void legacy_rv_advance(legacy_rv_state *s)
{ s->cursor=s->cursor?s->cursor-1u:LEGACY_RV_RING-1u; }

void legacy_rv_post_tick(legacy_rv_state *s,legacy_rv_controls *c,float phase_step)
{
    c->phase+=phase_step;if(c->phase>2.0f)c->phase=0.0f;
    legacy_rv_advance(s);
}

