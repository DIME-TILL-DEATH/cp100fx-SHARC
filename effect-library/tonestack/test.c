#include "tonestack.h"
#include <assert.h>
#include <complex.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define PI 3.14159265358979323846
#define LIMIT 17.9
static const ts_knobs center={10,10,10};
static const double rates[]={48000,48828.125};
static const double fixture[][4]={
 {0.36170488475341,0.8188133568683146,1.3245684051310256,1.373754232415056},
 {0.20864573736119568,0.6354505806180157,3.4236720388966044,2.9121006348833496},
 {0.286670571351302,0.7169768408008492,2.4419714078344317,2.544565800647613}
};
static const double f_fixture[]={32,250,1000,6000};
static double complex analog_response(const ts_analog a[3],double w)
{
    if(!a[0].order)return 1;
    double complex y=1,q=I*w;
    for(int i=0;i<3;++i)y*=(a[i].b[0]+q*(a[i].b[1]+q*a[i].b[2]))/(1+q*(a[i].a[1]+q*a[i].a[2]));
    return y;
}
static double complex digital_response(const ts_config *c,double omega)
{
    if(c->route==TS_ROUTE_NONE)return 1;
    const double complex z=cexp(-I*omega);double complex y=1;
    for(int i=0;i<3;++i){const ts_section *s=c->s+i;
        if(c->algorithm==TS_SOS)y*=(s->b[0]+z*(s->b[1]+z*s->b[2]))/(1+z*(s->a[0]+z*s->a[1]));
        else if(s->order==1){const double complex lp=s->norm*(1+z)/(1-z+2*s->norm*z);y*=s->b[0]*lp+s->b[1]*(1-lp);}
        else {const double complex one=1-z, gp=s->g*(1+z), t=2*s->g*z;
            const double complex den=one*one/s->norm+s->kpg*t*one+t*gp;
            y*=(s->b[0]*gp*gp+s->b[1]*gp*one+s->b[2]*one*one)/den;}
    }return y;
}
static ts_knobs grid_knobs(unsigned i){return (ts_knobs){i/441,(i/21)%21,i%21};}
static ts_knobs corner(unsigned i){return (ts_knobs){10*(i/9),10*((i/3)%3),10*(i%3)};}
/* Independent complex nodal solve: stamp all R/C elements directly at jw.
 * It shares component assumptions, not the RC polynomial/factoring method. */
static void stamp(double complex g[7][8],int i,int j,double complex v)
{
    g[i][i]+=v;if(j>=0){g[j][j]+=v;g[i][j]-=v;g[j][i]-=v;}
}
static double complex nodal(ts_mode mode,ts_knobs p,double w)
{
    const int split=mode==TS_MARSHALL,n=split?7:6;
    const double rt=split?220e3:250e3,rb=split?1e6:250e3,rm=split?22e3:10e3,rs=split?33e3:100e3;
    const double ct=split?470e-12:250e-12,cb=split?22e-9:100e-9,cm=split?22e-9:47e-9,source=split?1000:mode==TS_FENDER?40000:45000;
    const double t=pow(p.treble/20.0,split?1:2.5),m=pow(p.middle/20.0,mode==TS_FENDER?2.5:1);
    double complex g[7][8]={{0}};
    stamp(g,0,-1,1/source);g[0][n]=1/source;stamp(g,0,1,1/rs);stamp(g,2,3,1/fmax(1,rt*(1-t)));stamp(g,3,4,1/fmax(1,rt*t));stamp(g,3,-1,1e-6);stamp(g,4,5,1/fmax(1,rb*pow(p.bass/20.0,2.5)));
    if(split){stamp(g,5,6,1/fmax(1,rm*(1-m)));stamp(g,6,-1,1/fmax(1,rm*m));}else stamp(g,5,-1,1/fmax(1,rm*m));
    stamp(g,0,2,I*w*1000*ct);stamp(g,1,4,I*w*1000*cb);stamp(g,1,split?6:5,I*w*1000*cm);
    for(int i=0;i<n;++i){int k=i;for(int j=i+1;j<n;++j)if(cabs(g[j][i])>cabs(g[k][i]))k=j;
        for(int j=i;j<=n;++j){double complex tmp=g[i][j];g[i][j]=g[k][j];g[k][j]=tmp;}
        const double complex pivot=g[i][i];assert(cabs(pivot)>1e-20);for(int j=i;j<=n;++j)g[i][j]/=pivot;
        for(int k2=0;k2<n;++k2)if(k2!=i){const double complex q=g[k2][i];for(int j=i;j<=n;++j)g[k2][j]-=q*g[i][j];}
    }return g[3][n];
}
static void nodal_tests(void)
{
    double maxerr=0;const double w[]={.125,1,6.28,30,125};
    for(int m=TS_MARSHALL;m<=TS_MARK;++m)for(unsigned i=0;i<27;++i)for(unsigned j=0;j<27;++j){ts_analog a[3];assert(ts_sections((ts_mode)m,corner(i),corner(j),48000,a));
        for(int k=0;k<5;++k){const double complex r=nodal((ts_mode)m,corner(i),w[k])/nodal((ts_mode)m,corner(j),w[k]);const double err=cabs(analog_response(a,w[k])/r-1);maxerr=fmax(maxerr,err);assert(err<1e-6);}
    }printf("independent nodal complex relative error %.9g\n",maxerr);
}
static double max_mag[2],max_db_err[2],max_phase[2],max_rounded[2];static unsigned tested,guarded;
static void check(ts_mode m,ts_knobs target,ts_knobs ref,double fs,int check_raw)
{
    ts_config c[2];ts_design_info info[2];ts_analog a[3],raw[3];
    assert(ts_sections(m,target,ref,fs,a));memcpy(raw,a,sizeof(a));
    if(a[0].order){ts_design_info d;assert(ts_regularize(a,LIMIT,fs,&d));if(d.section>=0)++guarded;
        if(check_raw)assert(d.section==-1);
        assert(d.final_peak<=pow(10,LIMIT/20)*(1+1e-8));
    }
    for(int alg=0;alg<2;++alg){assert(ts_design(c+alg,m,(ts_algorithm)alg,target,ref,fs,LIMIT,info+alg));assert(c[alg].route==(a[0].order?((m==TS_MARSHALL||m==TS_LINEAR_POST)?TS_ROUTE_POST:TS_ROUTE_PRE):TS_ROUTE_NONE));}
    ++tested;
    for(int alg=0;alg<2;++alg)max_rounded[alg]=fmax(max_rounded[alg],20*log10(info[alg].rounded_peak));
    for(int j=0;j<=82;++j){const double f=j==0?0:j==82?fs/2:20*pow(1000,(j-1)/80.0),w=2*fs*tan(PI*f/fs)/1000;
        const double complex want=analog_response(a,w),r=analog_response(raw,w);
        assert(cabs(want)<=pow(10,LIMIT/20)*(1+1e-6));assert(cabs(want)<=cabs(r)*(1+1e-6));
        for(int alg=0;alg<2;++alg){const double complex got=digital_response(c+alg,2*PI*f/fs);const double db=20*log10(cabs(got)),err=fabs(20*log10(cabs(got/want))),phase=fabs(carg(got/want));
            max_mag[alg]=fmax(max_mag[alg],db);max_db_err[alg]=fmax(max_db_err[alg],err);max_phase[alg]=fmax(max_phase[alg],phase);
            if(!isfinite(db)||db>18||err>0.15||phase>0.02){fprintf(stderr,"FAIL mode=%d alg=%d fs=%g f=%g target=%u,%u,%u ref=%u,%u,%u db=%g err=%g phase=%g guard=%d\n",m,alg,fs,f,target.bass,target.middle,target.treble,ref.bass,ref.middle,ref.treble,db,err,phase,info[alg].section);assert(0);}
        }
    }
}
static void sample_tests(void)
{
    for(int m=TS_MARSHALL;m<=TS_MARK;++m)for(int alg=0;alg<2;++alg){ts_config c;ts_history h1,h2;assert(ts_design(&c,(ts_mode)m,(ts_algorithm)alg,(ts_knobs){4,12,16},center,48000,LIMIT,0));
        for(int f=0;f<4;++f){ts_history_reset(&h1);ts_history_reset(&h2);double ss=0,cc=0,w=2*PI*f_fixture[f]/48000;
            for(int n=0;n<48000;n+=32){float a[32],b[32];for(int j=0;j<32;++j)a[j]=b[j]=(float)(.01*sin(w*(n+j)));ts_process_fixed(&c,&h1,a,32);for(int j=0;j<32;++j)ts_process_fixed(&c,&h2,b+j,1);assert(!memcmp(a,b,sizeof(a)));for(int j=0;j<32;++j){assert(isfinite(a[j]));if(n+j>=24000){ss+=a[j]*sin(w*(n+j));cc+=a[j]*cos(w*(n+j));}}}
            assert(fabs(20*log10(hypot(ss,cc)/(12000*.01*fixture[m-TS_MARSHALL][f])))<.01);
        }
    }
}
static unsigned rng=12345;
static unsigned random_u(void){rng=1664525u*rng+1013904223u;return rng;}
static void stress(void)
{
    double peak[2]={0},state_peak[2]={0},worst_esr=0;
    const ts_knobs pairs[][2]={{{20,20,0},{0,0,0}},{{0,20,20},{0,0,0}},{{20,10,0},{0,0,0}},{{0,0,0},{20,20,20}},{{20,20,20},{1,1,1}},{{1,1,1},{20,20,20}},{{20,0,20},{10,10,10}}};
    for(int r=0;r<2;++r)for(int m=TS_LINEAR_PRE;m<=TS_MARK;++m)for(unsigned p=0;p<sizeof(pairs)/sizeof(pairs[0]);++p){
        ts_config c[2];ts_history h[2];for(int alg=0;alg<2;++alg){assert(ts_design(c+alg,(ts_mode)m,(ts_algorithm)alg,pairs[p][0],pairs[p][1],rates[r],LIMIT,0));ts_history_reset(h+alg);}
        double energy=0,err=0;
        for(unsigned n=0;n<65536;++n){const float input=n<16384?(float)((double)(random_u()>>8)/16777216.0*.2-.1):n==16384?.1f:0;float y[2]={input,input};
            for(int alg=0;alg<2;++alg){ts_process_fixed(c+alg,h+alg,y+alg,1);assert(isfinite(y[alg]));peak[alg]=fmax(peak[alg],fabs(y[alg]));for(int i=0;i<3;++i)for(int j=0;j<2;++j){assert(isfinite(h[alg].z[i][j]));state_peak[alg]=fmax(state_peak[alg],fabs(h[alg].z[i][j]));}if(n>65000)assert(fabs(y[alg])<1e-5);}
            energy+=(double)y[1]*y[1];const double d=(double)y[0]-y[1];err+=d*d;
        }worst_esr=fmax(worst_esr,err/fmax(energy,1e-30));assert(err/fmax(energy,1e-30)<1e-4);
    }printf("noise/impulse peak %.9g %.9g, internal states %.9g %.9g, max SOS vs TPT ESR %.9g\n",peak[0],peak[1],state_peak[0],state_peak[1],worst_esr);
}
static void transitions(void)
{
    ts_instance a,b;ts_init(&a);ts_init(&b);ts_config pre,post,none;ts_gain_state g,h;ts_gain_init(&g);ts_gain_init(&h);
    assert(ts_design(&pre,TS_MARK,TS_SOS,(ts_knobs){20,0,20},center,48000,LIMIT,0));
    assert(ts_design(&post,TS_MARSHALL,TS_TPT,(ts_knobs){0,20,20},center,48000,LIMIT,0));
    assert(ts_design(&none,TS_NONE,TS_SOS,center,center,48000,LIMIT,0));
    float multiplier;assert(ts_gain_prepare(&multiplier,20,0,1.8,12));assert(fabs(multiplier-pow(10,12.0/20))<1e-6);assert(!ts_gain_prepare(&multiplier,21,0,1.8,12));
    assert(ts_gain_prepare(&multiplier,10,10,1.8,12)&&multiplier==1);
    double step=0;float last=0;
    for(int block=0;block<100;++block){const ts_config *p=block==0?&pre:block==12?&post:block==13?&pre:block==14?&post:block==40?&none:0;
        if(p){ts_request(&a,p);ts_request(&b,p);}
        if(block==6){ts_gain_request(&g,2);ts_gain_request(&h,2);}if(block==20){ts_gain_request(&g,1);ts_gain_request(&h,1);}
        const ts_route ra=ts_begin_block(&a),rb=ts_begin_block(&b);assert(ra==rb);if(block>=20&&block<40)assert(ra==TS_ROUTE_POST);if(block>=44)assert(ra==TS_ROUTE_NONE);
        float x[32],y[32];for(int j=0;j<32;++j)x[j]=y[j]=(float)(.02*sin(2*PI*250*(block*32+j)/48000));
        ts_gain_process(&g,x,32);for(int j=0;j<32;++j)ts_gain_process(&h,y+j,1);assert(!memcmp(x,y,sizeof(x)));
        ts_process(&a,x,32);for(int j=0;j<32;++j)ts_process(&b,y+j,1);assert(!memcmp(x,y,sizeof(x)));
        for(int j=0;j<32;++j){assert(isfinite(x[j]));step=fmax(step,fabs(x[j]-last));last=x[j];if(block>=44)assert(x[j]==(float)(.02*sin(2*PI*250*(block*32+j)/48000)));}
    }
    printf("transition test max sample step %.9g (not a listening test)\n",step);assert(step<.1);
}
int main(int argc,char **argv)
{
    (void)argv;const int quick=argc>1;clock_t start=clock();sample_tests();nodal_tests();stress();transitions();
    for(int r=0;r<2;++r)for(int m=TS_MARSHALL;m<=TS_MARK;++m){for(unsigned i=0;i<9261;i+=quick?37:1){check((ts_mode)m,grid_knobs(i),center,rates[r],1);check((ts_mode)m,center,grid_knobs(i),rates[r],0);}for(unsigned i=0;i<(quick?64u:1024u);++i){const ts_knobs a=grid_knobs(random_u()%9261),b=grid_knobs(random_u()%9261);check((ts_mode)m,a,b,rates[r],0);}for(unsigned i=0;i<27;++i)for(unsigned j=0;j<27;++j)if(i!=j)check((ts_mode)m,corner(i),corner(j),rates[r],0);}
    for(int r=0;r<2;++r)for(int m=TS_LINEAR_PRE;m<=TS_LINEAR_POST;++m)for(unsigned i=0;i<27;++i)for(unsigned j=0;j<27;++j)check((ts_mode)m,corner(i),corner(j),rates[r],0);
    printf("rounded full-band bound SOS/TPT %.9g %.9g dB\n",max_rounded[0],max_rounded[1]);
    printf("%u pairs, %u guarded; max dB SOS/TPT %.9g %.9g; max magnitude error %.9g %.9g dB; max phase error %.9g %.9g rad; %.3f host seconds\n",tested,guarded,max_mag[0],max_mag[1],max_db_err[0],max_db_err[1],max_phase[0],max_phase[1],(double)(clock()-start)/CLOCKS_PER_SEC);
    return 0;
}
