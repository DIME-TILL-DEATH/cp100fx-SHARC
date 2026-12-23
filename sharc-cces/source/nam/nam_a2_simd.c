#include "nam_a2_simd.h"

int nam_a2_simd_conv8(const float NAM_A2_DM * restrict history,
                      const float NAM_A2_PM * restrict weights,
                      const float NAM_A2_PM * restrict bias,
                      float NAM_A2_DM * restrict output,
                      unsigned int taps)
{
    unsigned int out;
    unsigned int tap;
    unsigned int input;

    if (history == 0 || weights == 0 || bias == 0 || output == 0 ||
        (taps != 6u && taps != 15u))
        return -1;

    /*
     * Seed the accumulators separately. The MAC loop below is deliberately
     * ordered tap -> input -> output so the SIMD loop is innermost and has
     * eight independent adjacent output iterations.
     */
    for (out = 0u; out < NAM_A2_SIMD_CHANNELS; ++out)
        output[out] = bias[out];

    for (tap = 0u; tap < taps; ++tap)
    {
        const unsigned int history_base = tap * NAM_A2_SIMD_CHANNELS;

        for (input = 0u; input < NAM_A2_SIMD_CHANNELS; ++input)
        {
            const float history_value = history[history_base + input];
            const unsigned int weight_base =
                (tap * NAM_A2_SIMD_CHANNELS + input) *
                NAM_A2_SIMD_CHANNELS;

#if !defined(NAM_A2_SIMD_HOST_TEST)
#pragma SIMD_for
#endif
            for (out = 0u; out < NAM_A2_SIMD_CHANNELS; ++out)
                output[out] += history_value * weights[weight_base + out];
        }
    }

    return 0;
}
