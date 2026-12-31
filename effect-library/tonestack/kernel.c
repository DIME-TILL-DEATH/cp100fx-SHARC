#include "tonestack.h"
#include <math.h>
#include <string.h>

void ts_history_reset(ts_history *h){memset(h,0,sizeof(*h));}
static inline float sos2(const ts_section *s,float z[2],float x)
{
    const float y=s->b[0]*x+z[0];z[0]=s->b[1]*x-s->a[0]*y+z[1];z[1]=s->b[2]*x-s->a[1]*y;return y;
}
static inline float sos1(const ts_section *s,float z[2],float x)
{
    const float y=s->b[0]*x+z[0];z[0]=s->b[1]*x-s->a[0]*y;return y;
}
static inline float tpt2(const ts_section *s,float z[2],float x)
{
    const float hp=(x-s->kpg*z[0]-z[1])*s->norm,v0=s->g*hp,bp=z[0]+v0,v1=s->g*bp,lp=z[1]+v1;
    z[0]=bp+v0;z[1]=lp+v1;return s->b[0]*lp+s->b[1]*bp+s->b[2]*hp;
}
static inline float tpt1(const ts_section *s,float z[2],float x)
{
    const float v=(x-z[0])*s->norm,lp=z[0]+v;z[0]=lp+v;return s->b[0]*lp+s->b[1]*(x-lp);
}
static inline float tick_sos(const ts_config *c,ts_history *h,float x)
{
    float y=sos2(c->s,h->z[0],x);y=sos2(c->s+1,h->z[1],y);
    return c->s[2].order==1?sos1(c->s+2,h->z[2],y):sos2(c->s+2,h->z[2],y);
}
static inline float tick_tpt(const ts_config *c,ts_history *h,float x)
{
    float y=tpt2(c->s,h->z[0],x);y=tpt2(c->s+1,h->z[1],y);
    return c->s[2].order==1?tpt1(c->s+2,h->z[2],y):tpt2(c->s+2,h->z[2],y);
}
void ts_process_fixed(const ts_config *c,ts_history *h,float *x,size_t frames)
{
    if(c->route==TS_ROUTE_NONE)return;
    if(c->algorithm==TS_SOS)for(size_t n=0;n<frames;++n)x[n]=tick_sos(c,h,x[n]);
    else for(size_t n=0;n<frames;++n)x[n]=tick_tpt(c,h,x[n]);
}
static int equal_config(const ts_config *a,const ts_config *b)
{
    if(a->route==TS_ROUTE_NONE&&b->route==TS_ROUTE_NONE)return 1;
    if(a->route!=b->route||a->mode!=b->mode||a->algorithm!=b->algorithm)return 0;
    for(int i=0;i<3;++i){const ts_section *s=a->s+i,*t=b->s+i;if(s->order!=t->order||s->g!=t->g||s->kpg!=t->kpg||s->norm!=t->norm)return 0;for(int j=0;j<3;++j)if(s->b[j]!=t->b[j])return 0;for(int j=0;j<2;++j)if(s->a[j]!=t->a[j])return 0;}
    return 1;
}
void ts_init(ts_instance *s){memset(s,0,sizeof(*s));}
void ts_request(ts_instance *s,const ts_config *p)
{
    if(equal_config(&s->active,p)){s->waiting=0;return;}
    s->pending=*p;s->waiting=1;
}
ts_route ts_begin_block(ts_instance *s)
{
    if(s->waiting&&!s->mix){s->active=s->pending;s->waiting=0;ts_history_reset(&s->history);}
    return s->active.route;
}
void ts_process(ts_instance *s,float *x,size_t frames)
{
    if(s->active.route==TS_ROUTE_NONE)return;
    size_t n=0;
    while(n<frames&&(s->waiting||s->mix<TS_RAMP_FRAMES)){
        if(s->waiting){if(!s->mix)return;--s->mix;}else ++s->mix;
        const float in=x[n],wet=s->active.algorithm==TS_SOS?tick_sos(&s->active,&s->history,in):tick_tpt(&s->active,&s->history,in);
        if(s->mix==TS_RAMP_FRAMES)x[n]=wet;
        else if(s->mix)x[n]=in+(wet-in)*(s->mix*(1.0f/TS_RAMP_FRAMES));
        ++n;
    }
    if(n<frames)ts_process_fixed(&s->active,&s->history,x+n,frames-n);
}
int ts_gain_prepare(float *out,unsigned gain,unsigned capture,double db_per_unit,double limit_db)
{
    if(!out||gain>20||capture>20||!isfinite(db_per_unit)||db_per_unit<=0||!isfinite(limit_db)||limit_db<=0||limit_db>60)return 0;
    const double db=fmax(-limit_db,fmin(limit_db,((double)gain-capture)*db_per_unit/2));*out=(float)pow(10,db/20);return 1;
}
void ts_gain_init(ts_gain_state *s){*s=(ts_gain_state){1,1,0,0};}
void ts_gain_request(ts_gain_state *s,float multiplier)
{
    if(!(multiplier>0&&isfinite(multiplier))||multiplier==s->target)return;
    s->target=multiplier;s->remaining=TS_RAMP_FRAMES;s->step=(multiplier-s->current)*(1.0f/TS_RAMP_FRAMES);
}
void ts_gain_process(ts_gain_state *s,float *x,size_t frames)
{
    size_t n=0;for(;n<frames&&s->remaining;++n){s->current+=s->step;if(!--s->remaining)s->current=s->target;x[n]*=s->current;}
    if(s->current!=1)for(;n<frames;++n)x[n]*=s->current;
}
