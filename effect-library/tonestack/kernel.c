/* Standalone research kernel. No firmware or NAM dependencies.
 * Analog sections use q=s/1000, a0=1, orders 2,2,1.
 * Prepare in foreground; caller owns configuration and history.
 */
#include <math.h>
#include <stddef.h>
#include <string.h>

typedef struct { double b[3], a[3]; } ts_analog;
typedef enum { TS_SOS, TS_TPT } ts_algorithm;
typedef struct { float b[3], a[2], g, kpg, norm; } ts_section;
typedef struct { ts_section s[3]; float alpha; ts_algorithm algorithm; } ts_config;
typedef struct { float z[3][2]; } ts_state;

int ts_prepare(ts_config *out, const ts_analog input[3], double fs,
               ts_algorithm algorithm, double alpha)
{
    ts_config next = {0};
    if (!out || !input || !isfinite(fs) || fs <= 0 || !isfinite(alpha) ||
        alpha < 0 || alpha > 1 || (algorithm != TS_SOS && algorithm != TS_TPT)) return 0;
    next.alpha = (float)alpha;
    next.algorithm = algorithm;
    for (unsigned i = 0; i < 3; ++i) {
        const ts_analog *p = &input[i];
        ts_section *s = &next.s[i];
        const double a = p->a[1], b = p->a[2], k = 2*fs/1000;
        if (p->a[0] != 1 || !isfinite(a) || a <= 0 || !isfinite(b) ||
            (i < 2 ? b <= 0 : (b != 0 || p->b[2] != 0))) return 0;
        for (unsigned j = 0; j < 3; ++j) if (!isfinite(p->b[j])) return 0;
        if (algorithm == TS_SOS) {
            const double d = 1+a*k+b*k*k;
            s->b[0] = (float)((p->b[0]+p->b[1]*k+p->b[2]*k*k)/d);
            s->b[1] = (float)((i < 2 ? 2*(p->b[0]-p->b[2]*k*k) : p->b[0]-p->b[1]*k)/d);
            s->b[2] = i < 2 ? (float)((p->b[0]-p->b[1]*k+p->b[2]*k*k)/d) : 0;
            s->a[0] = (float)((i < 2 ? 2*(1-b*k*k) : 1-a*k)/d);
            s->a[1] = i < 2 ? (float)((1-a*k+b*k*k)/d) : 0;
            if (!(fabsf(s->a[1]) < 1 && 1.0+(double)s->a[0]+s->a[1] > 0 &&
                  1.0-(double)s->a[0]+s->a[1] > 0)) return 0;
        } else {
            const double w = i < 2 ? 1/sqrt(b) : 1/a;
            const double g = w/k, kpg = a*w+g;
            s->g = (float)g;
            s->kpg = (float)kpg;
            s->norm = (float)(i < 2 ? 1/(1+g*kpg) : g/(1+g));
            s->b[0] = (float)p->b[0];
            s->b[1] = (float)(p->b[1]*w);
            s->b[2] = (float)(p->b[2]*w*w);
            if (!(s->g > 0 && s->norm > 0 && isfinite(s->g) && isfinite(s->kpg) && isfinite(s->norm))) return 0;
        }
        for (unsigned j = 0; j < 3; ++j) if (!isfinite(s->b[j])) return 0;
    }
    *out = next;
    return 1;
}

void ts_reset(ts_state *state) { memset(state, 0, sizeof(*state)); }

void ts_process(const ts_config *c, ts_state *state, float *samples, size_t frames)
{
    if (c->alpha == 0) return; /* exact bypass, caller manages reset/re-enable */
    for (size_t n = 0; n < frames; ++n) {
        const float x = samples[n];
        float y = c->alpha*x; /* guard before the cascade, not after amplification */
        for (unsigned i = 0; i < 3; ++i) {
            const ts_section *s = &c->s[i];
            float *z = state->z[i];
            if (c->algorithm == TS_SOS) {
                const float v = s->b[0]*y+z[0];
                z[0] = s->b[1]*y-s->a[0]*v+z[1];
                z[1] = s->b[2]*y-s->a[1]*v;
                y = v;
            } else if (i < 2) {
                const float hp = (y-s->kpg*z[0]-z[1])*s->norm;
                const float bp = z[0]+s->g*hp;
                const float lp = z[1]+s->g*bp;
                z[0] = bp+s->g*hp;
                z[1] = lp+s->g*bp;
                y = s->b[0]*lp+s->b[1]*bp+s->b[2]*hp;
            } else {
                const float v = (y-z[0])*s->norm;
                const float lp = z[0]+v;
                z[0] = lp+v;
                y = s->b[0]*lp+s->b[1]*(y-lp);
            }
        }
        samples[n] = y+(1-c->alpha)*x;
    }
}

/* Research gain law: display units = integer / 2. Clamp in dB. */
int ts_gain(float *out, unsigned gain, unsigned capture, double db_per_unit, double limit_db)
{
    if (!out || gain > 20 || capture > 20 || !isfinite(db_per_unit) || db_per_unit <= 0 ||
        !isfinite(limit_db) || limit_db <= 0 || limit_db > 60) return 0;
    const double db = fmax(-limit_db, fmin(limit_db, ((double)gain-capture)*db_per_unit/2));
    *out = (float)pow(10, db/20);
    return 1;
}

#ifdef TS_TEST
#include <assert.h>
#include <stdio.h>
/* Mark, B/M/T 2/6/8 relative to 5/5/5; from independent RC oracle. */
static const ts_analog fixture[3] = {
    {{0.250349143262534,0.1416696300680544,0.01578584354176622},{1,0.32958485591562053,0.061873509180081075}},
    {{1,1.2681610206820275,0.08384163755654639},{1,0.20720933216273427,0.009306326576010162}},
    {{1,25.062899715376993,0},{1,22.49728732985083,0}}
};
int main(void)
{
    const double freqs[] = {32,250,1000,6000};
    const double expected[] = {0.286670571351302,0.7169768408008492,2.4419714078344317,2.544565800647613};
    float gain;
    assert(ts_gain(&gain,10,10,1.8,12) && gain == 1);
    assert(ts_gain(&gain,20,0,1.8,12) && fabs(gain-pow(10,12.0/20)) < 1e-6);
    assert(!ts_gain(&gain,21,0,1.8,12));
    for (unsigned alg = 0; alg < 2; ++alg) {
        ts_config c;
        ts_state a,b;
        assert(ts_prepare(&c,fixture,48000,(ts_algorithm)alg,1));
        double maxerr = 0;
        for (unsigned f = 0; f < 4; ++f) {
            ts_reset(&a); ts_reset(&b);
            double ss = 0, cc = 0, w = 2*acos(-1.0)*freqs[f]/48000;
            for (unsigned n = 0; n < 48000; n += 32) {
                float x[32], y[32];
                for (unsigned j = 0; j < 32; ++j) x[j] = y[j] = (float)(0.01*sin(w*(n+j)));
                ts_process(&c,&a,x,32);
                for (unsigned j = 0; j < 32; ++j) ts_process(&c,&b,y+j,1);
                assert(!memcmp(x,y,sizeof(x))); /* partition invariance */
                for (unsigned j = 0; j < 32; ++j) {
                    assert(isfinite(x[j]));
                    if (n+j >= 24000) { ss += x[j]*sin(w*(n+j)); cc += x[j]*cos(w*(n+j)); }
                }
            }
            const double err = fabs(20*log10(hypot(ss,cc)/(12000*0.01*expected[f])));
            maxerr = fmax(maxerr,err);
            assert(err < 0.01);
        }
        c.alpha = 0;
        float dry[] = {1,-0.5f,0.25f,0}, copy[4];
        memcpy(copy,dry,sizeof(dry));
        ts_process(&c,&a,dry,4);
        assert(!memcmp(copy,dry,sizeof(dry)));
        printf("%s max sine error %.9g dB, partition and bypass OK\n",alg ? "TPT" : "SOS",maxerr);
    }
    return 0;
}
#endif
