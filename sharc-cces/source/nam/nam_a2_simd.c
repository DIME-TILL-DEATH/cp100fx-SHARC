#include "nam_a2_simd.h"

int nam_a2_simd_conv8(const float NAM_A2_DM * restrict history,
                      const float NAM_A2_PM * restrict weights,
                      const float NAM_A2_PM * restrict bias,
                      float NAM_A2_DM * restrict output,
                      unsigned int taps)
{
    unsigned int out;

    if (history == 0 || weights == 0 || bias == 0 || output == 0 ||
        (taps != 6u && taps != 15u))
        return -1;

    /* Adjacent outputs access adjacent coefficients and output locations. */
#if !defined(NAM_A2_SIMD_HOST_TEST)
#pragma SIMD_for
#endif
    for (out = 0u; out < NAM_A2_SIMD_CHANNELS; ++out)
    {
        float sum = bias[out];
        unsigned int tap;
        unsigned int input;

        for (tap = 0u; tap < taps; ++tap)
        {
            const unsigned int history_base = tap * NAM_A2_SIMD_CHANNELS;
            const unsigned int weight_base =
                (tap * NAM_A2_SIMD_CHANNELS) * NAM_A2_SIMD_CHANNELS + out;

            for (input = 0u; input < NAM_A2_SIMD_CHANNELS; ++input)
                sum += weights[weight_base + input * NAM_A2_SIMD_CHANNELS] *
                       history[history_base + input];
        }
        output[out] = sum;
    }
    return 0;
}
