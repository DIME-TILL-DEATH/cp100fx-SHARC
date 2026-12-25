/* Opt in for standalone DEV_BOARD profiling in both C and ASM. */
#ifndef CP100FX_NAM_PROFILE
#define CP100FX_NAM_PROFILE 0
#endif

#ifndef CP100FX_NAM_TRAINED
#define CP100FX_NAM_TRAINED 0
#endif
#if CP100FX_NAM_TRAINED && !CP100FX_NAM_PROFILE
#error Trained profile requires CP100FX_NAM_PROFILE=1
#endif
