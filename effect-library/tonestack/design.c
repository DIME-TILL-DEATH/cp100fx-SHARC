#include "tonestack.h"
#include <float.h>
#include <math.h>
#if DBL_MANT_DIG < 53
#error Tone stack preparation requires at least binary64 double precision
#endif
#include <string.h>

#define PI 3.14159265358979323846
#define N 7
#define DEG 6
#define PEAK_MARGIN 1.000001

typedef struct { double rt,rb,rm,rs,ct,cb,cm,source,load,tt,tm; int split; } model;
static const model models[] = {
    {220e3,1e6,22e3,33e3,470e-12,22e-9,22e-9,1e3,1e6,1,1,1},
    {250e3,250e3,10e3,100e3,250e-12,100e-9,47e-9,40e3,1e6,2.5,2.5,0},
    {250e3,250e3,10e3,100e3,250e-12,100e-9,47e-9,45e3,1e6,2.5,1,0}
};
typedef struct { double a[4], b[3]; } poly;
static int valid_knobs(ts_knobs k) { return k.bass<=20 && k.middle<=20 && k.treble<=20; }
static int equal_knobs(ts_knobs a,ts_knobs b) { return a.bass==b.bass && a.middle==b.middle && a.treble==b.treble; }
static int valid_fs(double fs) { return isfinite(fs) && fs>=44100 && fs<=96000; }
static void resistor(double g[N][N+4],int i,int j,double r)
{
    const double v=1/fmax(1,r); g[i][i]+=v;
    if(j>=0){g[j][j]+=v;g[i][j]-=v;g[j][i]-=v;}
}
static int solve(double a[N][N+4],int n)
{
    for(int i=0;i<n;++i){
        int k=i; for(int j=i+1;j<n;++j) if(fabs(a[j][i])>fabs(a[k][i])) k=j;
        for(int j=i;j<n+4;++j){double t=a[i][j];a[i][j]=a[k][j];a[k][j]=t;}
        const double p=a[i][i];if(!(fabs(p)>1e-20))return 0;
        for(int j=i;j<n+4;++j)a[i][j]/=p;
        for(int l=0;l<n;++l)if(l!=i){const double q=a[l][i];for(int j=i;j<n+4;++j)a[l][j]-=q*a[i][j];}
    }return 1;
}
static double dot(const double a[3],const double b[3]) { return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]; }
static int circuit(const model *m,ts_knobs p,poly *out)
{
    double g[N][N+4]={{0}},v[3][3],u[3],k[3],mu[3],m2u[3];
    const int n=m->split?7:6, i[3]={0,1,1},j[3]={2,4,m->split?6:5};
    const double c[3]={m->ct*1000,m->cb*1000,m->cm*1000};
    const double t=pow(p.treble/20.0,m->tt),mid=pow(p.middle/20.0,m->tm);
    resistor(g,0,-1,m->source);g[0][n]=1/m->source;resistor(g,0,1,m->rs);
    resistor(g,2,3,m->rt*(1-t));resistor(g,3,4,m->rt*t);resistor(g,3,-1,m->load);
    resistor(g,4,5,m->rb*pow(p.bass/20.0,2.5));
    if(m->split){resistor(g,5,6,m->rm*(1-mid));resistor(g,6,-1,m->rm*mid);}
    else resistor(g,5,-1,m->rm*mid);
    for(int l=0;l<3;++l){g[i[l]][n+l+1]=1;g[j[l]][n+l+1]=-1;}
    if(!solve(g,n)||fabs(g[3][n])>1e-10)return 0;
    for(int l=0;l<3;++l){
        u[l]=g[i[l]][n]-g[j[l]][n];k[l]=-g[3][n+l+1]*c[l];
        for(int h=0;h<3;++h)v[l][h]=(g[i[l]][n+h+1]-g[j[l]][n+h+1])*c[h];
    }
    const double a1=v[0][0]+v[1][1]+v[2][2];double a2=0;
    for(int l=0;l<3;++l)for(int h=l+1;h<3;++h)a2+=v[l][l]*v[h][h]-v[l][h]*v[h][l];
    const double a3=v[0][0]*(v[1][1]*v[2][2]-v[1][2]*v[2][1])-v[0][1]*(v[1][0]*v[2][2]-v[1][2]*v[2][0])+v[0][2]*(v[1][0]*v[2][1]-v[1][1]*v[2][0]);
    for(int l=0;l<3;++l)mu[l]=dot(v[l],u);
    for(int l=0;l<3;++l)m2u[l]=dot(v[l],mu);
    out->a[0]=1;out->a[1]=a1;out->a[2]=a2;out->a[3]=a3;out->b[0]=dot(k,u);
    for(int l=0;l<3;++l)m2u[l]+=a2*u[l]-a1*mu[l];
    out->b[2]=dot(k,m2u);for(int l=0;l<3;++l)mu[l]=a1*u[l]-mu[l];out->b[1]=dot(k,mu);
    for(int l=0;l<3;++l)if(!(out->a[l+1]>0&&out->b[l]>0&&isfinite(out->a[l+1])&&isfinite(out->b[l])))return 0;
    return 1;
}
static int factors(const poly *p,double r[3])
{
    const double sum=p->a[1],b=p->a[2]/(sum*sum),c=p->a[3]/(sum*sum*sum);
    const double d=sqrt(fmax(0,1-3*b)),lo=b/(1+d),hi=(1+d)/3,edge[]={0,lo,hi,1};
    for(int i=0;i<3;++i){double l=edge[i],h=edge[i+1];for(int j=0;j<58;++j){double x=(l+h)*0.5,f=((x-1)*x+b)*x-c;if((f>0)==(i!=1))h=x;else l=x;}r[i]=(l+h)*0.5*sum;if(!(r[i]>0))return 0;}
    return fabs(r[0]*r[1]*r[2]/p->a[3]-1)<1e-5;
}
static void linear_section(ts_analog *s,int i,double gain,double fs)
{
    static const double hz[]={120,800,6000};
    const double a=pow(10,gain/40),w=2*fs*tan(PI*hz[i]/fs)/1000,root=sqrt(2*a);
    s->order=2;s->a[0]=1;
    if(i==0){s->b[0]=a*a;s->b[1]=a*root/w;s->b[2]=a/(w*w);s->a[1]=root/w;s->a[2]=a/(w*w);}
    else if(i==1){s->b[0]=1;s->b[1]=a/(0.7*w);s->b[2]=1/(w*w);s->a[1]=1/(a*0.7*w);s->a[2]=s->b[2];}
    else {s->b[0]=1;s->b[1]=root/w;s->b[2]=a/(w*w);s->a[1]=root/(a*w);s->a[2]=1/(a*w*w);}
}
int ts_sections(ts_mode mode,ts_knobs target,ts_knobs capture,double fs,ts_analog out[3])
{
    if(!out||mode<TS_NONE||mode>TS_MARK||!valid_knobs(target)||!valid_knobs(capture)||!valid_fs(fs))return 0;
    ts_analog s[3]={0};
    if(mode!=TS_NONE&&!equal_knobs(target,capture)){
        if(mode==TS_LINEAR_PRE||mode==TS_LINEAR_POST){
            linear_section(s,0,0.6*((double)target.bass-capture.bass),fs);
            linear_section(s+1,1,0.6*((double)target.middle-capture.middle),fs);
            linear_section(s+2,2,0.6*((double)target.treble-capture.treble),fs);
        }else{
            poly t,p;double tr[3],pr[3];const model *m=&models[mode-TS_MARSHALL];
            if(!circuit(m,target,&t)||!circuit(m,capture,&p)||!factors(&t,tr)||!factors(&p,pr))return 0;
            s[0].order=s[1].order=2;s[2].order=1;
            for(int i=0;i<3;++i){s[0].b[i]=t.b[i]/p.b[0];s[0].a[i]=p.b[i]/p.b[0];}
            s[1].b[0]=s[1].a[0]=1;s[1].b[1]=pr[0]+pr[1];s[1].a[1]=tr[0]+tr[1];s[1].b[2]=pr[0]*pr[1];s[1].a[2]=tr[0]*tr[1];
            s[2].b[0]=s[2].a[0]=1;s[2].b[1]=pr[2];s[2].a[1]=tr[2];
        }
    }
    memcpy(out,s,sizeof(s));return 1;
}
static double mag(const ts_analog *s,double w)
{
    if(!isfinite(w))return fabs(s->b[s->order]/s->a[s->order]);
    return hypot(s->b[0]-s->b[2]*w*w,s->b[1]*w)/hypot(1-s->a[2]*w*w,s->a[1]*w);
}
static double response(const ts_analog s[3],double w) { return mag(s,w)*mag(s+1,w)*mag(s+2,w); }
static double section_peak(const ts_analog *s)
{
    const double b0=s->b[0],b1=s->b[1],b2=s->b[2],a1=s->a[1],a2=s->a[2];
    const double p0=b0*b0,p1=b1*b1-2*b0*b2,p2=b2*b2,q1=a1*a1-2*a2,q2=a2*a2;
    const double a=p2*q1-p1*q2,b=2*(p2-p0*q2),c=p1-p0*q1;
    double peak=fmax(fabs(b0),mag(s,INFINITY)),r[2]={-1,-1};
    if(a==0){if(b!=0)r[0]=-c/b;}
    else {const double d=b*b-4*a*c;if(d>=0){const double z=-0.5*(b+copysign(sqrt(d),b));if(z==0)r[0]=-b/(2*a);else {r[0]=z/a;r[1]=c/z;}}}
    for(int i=0;i<2;++i)if(r[i]>0&&isfinite(r[i]))peak=fmax(peak,mag(s,sqrt(r[i])));
    return peak;
}
static void convolve(double p[DEG+1],int degree,const double a[3],int order)
{
    double t[DEG+1]={0};for(int i=0;i<=degree;++i)for(int j=0;j<=order;++j)t[i+j]+=p[i]*a[j];memcpy(p,t,sizeof(t));
}
static void split(const double a[DEG+1],int n,double left[DEG+1],double right[DEG+1])
{
    double row[DEG+1];memcpy(row,a,sizeof(row));left[0]=row[0];right[n]=row[n];
    for(int j=1;j<=n;++j){for(int i=0;i<=n-j;++i)row[i]=(row[i]+row[i+1])*0.5;left[j]=row[0];right[n-j]=row[n-j];}
}
typedef struct { double lower,upper;unsigned nodes; } peak_work;
static int bound_node(const double p[DEG+1],const double q[DEG+1],int n,int depth,peak_work *w)
{
    if(++w->nodes>2048||!(q[0]>0&&q[n]>0))return 0;
    double bound=0;int positive=1;
    for(int i=0;i<=n;++i){if(!(q[i]>0)){positive=0;break;}bound=fmax(bound,p[i]/q[i]);}
    w->lower=fmax(w->lower,fmax(p[0]/q[0],p[n]/q[n]));
    if(positive&&(bound<=w->lower*1.00001||depth==40)){w->upper=fmax(w->upper,bound);return 1;}
    if(depth==40)return 0;
    double pl[DEG+1]={0},pr[DEG+1]={0},ql[DEG+1]={0},qr[DEG+1]={0};
    split(p,n,pl,pr);split(q,n,ql,qr);
    if(!(ql[n]>0))return 0;
    w->lower=fmax(w->lower,pl[n]/ql[n]);
    return bound_node(pr,qr,n,depth+1,w)&&bound_node(pl,ql,n,depth+1,w);
}
static double cascade_peak_n(const ts_analog s[3],int count)
{
    double p[DEG+1]={1},q[DEG+1]={1},product=1;int n=0;
    for(int i=0;i<count;++i){
        const double *b=s[i].b,*a=s[i].a;
        const double pp[]={b[0]*b[0],b[1]*b[1]-2*b[0]*b[2],b[2]*b[2]},qq[]={1,a[1]*a[1]-2*a[2],a[2]*a[2]};
        convolve(p,n,pp,(int)s[i].order);convolve(q,n,qq,(int)s[i].order);n+=(int)s[i].order;product*=section_peak(s+i);
    }
    double choose=1;for(int i=0;i<=n;++i){p[i]/=choose;q[i]/=choose;choose=choose*(n-i)/(i+1);}
    peak_work w={0,0,0};
    if(!bound_node(p,q,n,0,&w))return product*PEAK_MARGIN;
    return fmin(product,sqrt(fmax(w.lower,w.upper)))*PEAK_MARGIN;
}
static double cascade_peak(const ts_analog s[3]) { return cascade_peak_n(s,3); }
/* Scale the first two prefix transfers to <= unity without changing the
 * cascade response. No extra sample-time gain multiplies. */
static void scale_prefix(ts_analog a[3])
{
    const double g1=fmax(1,cascade_peak_n(a,1)),g2=fmax(1,cascade_peak_n(a,2));
    const double scales[]={1/g1,g1/g2,g2};
    for(int i=0;i<3;++i)for(int j=0;j<3;++j)a[i].b[j]*=scales[i];
}
static void alter(ts_analog dest[3],const ts_analog src[3],int i,double lambda)
{
    memcpy(dest,src,3*sizeof(*dest));ts_analog *s=dest+i;
    const double r=sqrt(lambda),d0=hypot(1,r*s->b[0]),d2=hypot(s->a[2],r*s->b[2]);
    const double extra=fmax(0,d0*d2-s->a[2]-lambda*s->b[0]*s->b[2]);
    const double d1=sqrt(s->a[1]*s->a[1]+lambda*s->b[1]*s->b[1]+2*extra);
    for(int k=0;k<3;++k)s->b[k]/=d0;
    s->a[1]=d1/d0;s->a[2]=d2/d0;
}
static void grid_lambda(const ts_analog s[3],double cap,double w,double lambda[3])
{
    double v[3]={mag(s,w),mag(s+1,w),mag(s+2,w)},m=v[0]*v[1]*v[2]/cap;
    if(m>1)for(int i=0;i<3;++i)lambda[i]=fmax(lambda[i],(m*m-1)/(v[i]*v[i]));
}
static int valid_sections(const ts_analog s[3])
{
    for(int i=0;i<3;++i){if(s[i].order<1||s[i].order>2||s[i].a[0]!=1||!(s[i].a[1]>0)|| (s[i].order==2?!(s[i].a[2]>0):(s[i].a[2]!=0||s[i].b[2]!=0)))return 0;for(int j=0;j<3;++j)if(!isfinite(s[i].a[j])||!isfinite(s[i].b[j])||s[i].b[j]<0)return 0;if(!(s[i].b[0]>0&&s[i].b[1]>0&&s[i].b[s[i].order]>0))return 0;}
    return 1;
}
int ts_regularize(ts_analog s[3],double limit_db,double fs,ts_design_info *info)
{
    if(!s||!valid_sections(s)||!valid_fs(fs)||!isfinite(limit_db)||limit_db<0||limit_db>30)return 0;
    const double cap=pow(10,limit_db/20),orig=cascade_peak(s);ts_design_info result={orig,orig,0,0,-1};
    if(!isfinite(orig))return 0;
    if(orig>cap){
        double lambda[3]={1e-12,1e-12,1e-12},best=INFINITY;ts_analog best_s[3];
        grid_lambda(s,cap,0,lambda);grid_lambda(s,cap,INFINITY,lambda);
        const double ratio=pow(10,1.0/15),step=pow(1000,1.0/80);double w=0.001;
        for(int i=0;i<=120;++i,w*=ratio)grid_lambda(s,cap,w,lambda);
        /* Compute audio-grid target once for all candidates. */
        double freq[81],ideal[81],f=20;
        for(int j=0;j<81;++j,f*=step){freq[j]=2*fs*tan(PI*f/fs)/1000;ideal[j]=fmin(cap,response(s,freq[j]));}
        for(int i=0;i<3;++i){
            double l=lambda[i],lower=0,bound;ts_analog c[3];alter(c,s,i,l);bound=cascade_peak(c);
            for(int j=0;j<64&&bound>cap;++j){lower=l;l*=fmax(2,fmin(16,(bound/cap)*(bound/cap)));alter(c,s,i,l);bound=cascade_peak(c);}
            if(!(bound<=cap))continue;
            for(int j=0;j<12;++j){double mid=(lower+l)*0.5;ts_analog trial[3];alter(trial,s,i,mid);const double b=cascade_peak(trial);if(b<=cap){l=mid;bound=b;memcpy(c,trial,sizeof(c));}else lower=mid;}
            double err=0;for(int j=0;j<81;++j){double e=log(response(c,freq[j])/ideal[j]);err+=e*e;}
            if(err<best){best=err;memcpy(best_s,c,sizeof(c));result.final_peak=bound;result.lambda=l;result.section=i;}
        }
        if(result.section<0||!valid_sections(best_s))return 0;
        memcpy(s,best_s,sizeof(best_s));
    }
    if(info)*info=result;
    return 1;
}
/* Recover the exact transfer of the rounded digital coefficients by inverse
 * bilinear substitution. Bounds apply to this linear system, not float
 * arithmetic under every possible input or during coefficient transitions. */
static int rounded_analog(const ts_config *c,double k,ts_analog a[3])
{
    memset(a,0,3*sizeof(*a));
    for(int i=0;i<3;++i){const ts_section *s=c->s+i;ts_analog *p=a+i;double b[3],d[3];p->order=s->order;
        if(c->algorithm==TS_SOS){
            b[0]=(double)s->b[0]+s->b[1]+s->b[2];d[0]=1+(double)s->a[0]+s->a[1];
            if(s->order==2){b[1]=2*((double)s->b[0]-s->b[2])/k;d[1]=2*(1-(double)s->a[1])/k;
                b[2]=((double)s->b[0]-s->b[1]+s->b[2])/(k*k);d[2]=(1-(double)s->a[0]+s->a[1])/(k*k);}
            else {b[1]=((double)s->b[0]-s->b[1])/k;d[1]=(1-(double)s->a[0])/k;b[2]=d[2]=0;}
        }else if(s->order==1){
            d[0]=s->norm;d[1]=(1-(double)s->norm)/k;d[2]=0;
            b[0]=s->b[0]*d[0];b[1]=s->b[1]*d[1];b[2]=0;
        }else {const double g=s->g,kg=s->kpg,n=s->norm;
            d[0]=g*g;d[1]=(kg*g-g*g)/k;d[2]=(1/n-kg*g)/(k*k);
            b[0]=s->b[0]*g*g;b[1]=s->b[1]*g/k;b[2]=s->b[2]/(k*k);
        }
        if(!(d[0]>0&&d[1]>0&&(s->order==1||d[2]>0)))return 0;
        for(int j=0;j<3;++j){p->a[j]=d[j]/d[0];p->b[j]=b[j]/d[0];if(!isfinite(p->a[j])||!isfinite(p->b[j]))return 0;}
    }return 1;
}
int ts_design(ts_config *out,ts_mode mode,ts_algorithm algorithm,ts_knobs target,ts_knobs capture,double fs,double limit_db,ts_design_info *info)
{
    ts_analog a[3];ts_config c={0};ts_design_info i={1,1,0,1,-1};
    if(!out||(algorithm!=TS_SOS&&algorithm!=TS_TPT)||!isfinite(limit_db)||limit_db<0||limit_db>30||!ts_sections(mode,target,capture,fs,a))return 0;
    c.mode=mode;c.algorithm=algorithm;
    if(a[0].order){
        if(!ts_regularize(a,limit_db,fs,&i))return 0;
        scale_prefix(a);
        c.route=(mode==TS_LINEAR_POST||mode==TS_MARSHALL)?TS_ROUTE_POST:TS_ROUTE_PRE;
        const double k=2*fs/1000;
        for(int j=0;j<3;++j){const ts_analog *p=a+j;ts_section *s=c.s+j;const double a1=p->a[1],a2=p->a[2];s->order=p->order;
            if(algorithm==TS_SOS){const double d=1+a1*k+a2*k*k;
                s->b[0]=(float)((p->b[0]+p->b[1]*k+p->b[2]*k*k)/d);
                s->b[1]=(float)((p->order==2?2*(p->b[0]-p->b[2]*k*k):p->b[0]-p->b[1]*k)/d);
                s->b[2]=p->order==2?(float)((p->b[0]-p->b[1]*k+p->b[2]*k*k)/d):0;
                s->a[0]=(float)((p->order==2?2*(1-a2*k*k):1-a1*k)/d);
                s->a[1]=p->order==2?(float)((1-a1*k+a2*k*k)/d):0;
                if(!(fabsf(s->a[1])<1&&1+(double)s->a[0]+s->a[1]>0&&1-(double)s->a[0]+s->a[1]>0))return 0;
            }else {const double w=p->order==2?1/sqrt(a2):1/a1,g=w/k,kpg=a1*w+g;
                s->g=(float)g;s->kpg=(float)kpg;s->norm=(float)(p->order==2?1/(1+g*kpg):g/(1+g));
                s->b[0]=(float)p->b[0];s->b[1]=(float)(p->b[1]*w);s->b[2]=(float)(p->b[2]*w*w);
                if(!(s->g>0&&s->norm>0&&isfinite(s->g)&&isfinite(s->kpg)&&isfinite(s->norm)))return 0;
            }for(int h=0;h<3;++h)if(!isfinite(s->b[h]))return 0;
        }
        ts_analog rounded[3];
        if(!rounded_analog(&c,k,rounded))return 0;
        i.rounded_peak=cascade_peak(rounded);
        if(!isfinite(i.rounded_peak)||i.rounded_peak>pow(10,(limit_db+0.1)/20))return 0;
    }
    *out=c;if(info)*info=i;return 1;
}
