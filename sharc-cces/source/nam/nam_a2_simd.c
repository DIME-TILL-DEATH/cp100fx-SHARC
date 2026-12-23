#include "nam_a2_simd.h"

int nam_a2_simd_conv8(const float NAM_A2_DM * restrict history,
                      const float NAM_A2_PM * restrict weights,
                      const float NAM_A2_PM * restrict bias,
                      float NAM_A2_DM * restrict output,
                      unsigned int taps)
{
    unsigned int out, tap, input;
    if (history == 0 || weights == 0 || bias == 0 || output == 0 ||
        (taps != 6u && taps != 15u)) return -1;
    for (out = 0u; out < 8u; ++out) output[out] = bias[out];
    for (tap = 0u; tap < taps; ++tap) {
        const unsigned int hb = tap * 8u;
        for (input = 0u; input < 8u; ++input) {
            const float h = history[hb + input];
            const unsigned int wb = (tap * 8u + input) * 8u;
#if !defined(NAM_A2_SIMD_HOST_TEST)
#pragma SIMD_for
#endif
            for (out = 0u; out < 8u; ++out)
                output[out] += h * weights[wb + out];
        }
    }
    return 0;
}

int nam_a2_scalar_conv8_control(const float NAM_A2_DM * restrict history,
                                const float NAM_A2_PM * restrict weights,
                                const float NAM_A2_PM * restrict bias,
                                float NAM_A2_DM * restrict output,
                                unsigned int taps)
{
    unsigned int out, tap, input;
    if (history == 0 || weights == 0 || bias == 0 || output == 0 ||
        (taps != 6u && taps != 15u)) return -1;
    for (out = 0u; out < 8u; ++out) output[out] = bias[out];
    for (tap = 0u; tap < taps; ++tap)
        for (input = 0u; input < 8u; ++input) {
            const float h = history[tap * 8u + input];
            const unsigned int wb = (tap * 8u + input) * 8u;
            for (out = 0u; out < 8u; ++out)
                output[out] += h * weights[wb + out];
        }
    return 0;
}

/* [tap][input][output] -> [output_pair][tap][input][lane]. */
int nam_a2_simd_pair_pack_weights(const float NAM_A2_PM * restrict source,
                                  float NAM_A2_PM * restrict packed,
                                  unsigned int taps)
{
    unsigned int pair, tap, input;
    if (source == 0 || packed == 0 || source == packed ||
        (taps != 6u && taps != 15u)) return -1;
    for (pair = 0u; pair < 4u; ++pair)
        for (tap = 0u; tap < taps; ++tap)
            for (input = 0u; input < 8u; ++input) {
                const unsigned int src = (tap * 8u + input) * 8u + pair * 2u;
                const unsigned int dst = ((pair * taps + tap) * 8u + input) * 2u;
                packed[dst] = source[src];
                packed[dst + 1u] = source[src + 1u];
            }
    return 0;
}

/*
 * HX-style scheduling experiment: PEx/PEy candidate accumulators correspond
 * to adjacent output channels of one sample. The pair-major layout keeps the
 * two coefficients adjacent. Only CCES assembly can prove PE pairing.
 */
int nam_a2_simd_pair_conv8(const float NAM_A2_DM * restrict history,
                           const float NAM_A2_PM * restrict pair_weights,
                           const float NAM_A2_PM * restrict bias,
                           float NAM_A2_DM * restrict output,
                           unsigned int taps)
{
    unsigned int pair, tap, input;
    if (history == 0 || pair_weights == 0 || bias == 0 || output == 0 ||
        (taps != 6u && taps != 15u)) return -1;
    for (pair = 0u; pair < 4u; ++pair) {
        float even = bias[pair * 2u];
        float odd = bias[pair * 2u + 1u];
        for (tap = 0u; tap < taps; ++tap)
            for (input = 0u; input < 8u; ++input) {
                const float h = history[tap * 8u + input];
                const unsigned int wb = ((pair * taps + tap) * 8u + input) * 2u;
                even += h * pair_weights[wb];
                odd += h * pair_weights[wb + 1u];
            }
        output[pair * 2u] = even;
        output[pair * 2u + 1u] = odd;
    }
    return 0;
}
