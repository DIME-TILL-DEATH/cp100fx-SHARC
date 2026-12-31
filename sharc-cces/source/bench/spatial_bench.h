#ifndef CP100FX_SPATIAL_BENCH_H
#define CP100FX_SPATIAL_BENCH_H
#include "../dsp/dsp_chain.h"
/* Serialized benchmark descriptors: deliberately NOT registered in the
 * production graph. The old kernels still need ISR-safe control publication
 * and wet-only retirement before their runtime ops can be admitted. */
extern const cp100fx_dsp_ops_t cp100fx_bench_delay_stereo;
extern const cp100fx_dsp_ops_t cp100fx_bench_reverb_classic_stereo;
extern const cp100fx_dsp_ops_t cp100fx_bench_reverb_spatial_stereo;
extern const cp100fx_dsp_ops_t cp100fx_bench_reverb_nonlinear_stereo;
extern const cp100fx_dsp_ops_t cp100fx_bench_reverb_legacy_spring_stereo;
extern const cp100fx_dsp_ops_t cp100fx_bench_spring_parametric_mono;
extern const cp100fx_dsp_ops_t cp100fx_bench_spring_parametric_stereo;
extern const cp100fx_dsp_ops_t cp100fx_bench_spring_hybrid_mono;
extern const cp100fx_dsp_ops_t cp100fx_bench_spring_hybrid_stereo;
unsigned cp100fx_spatial_bench_ring_words(unsigned module);
int cp100fx_spatial_bench_bind(unsigned module,void *ctx,float *primary,float *spare);
int cp100fx_spatial_bench_bind_ir(void *ctx,const float *coeff,unsigned taps);
#endif
