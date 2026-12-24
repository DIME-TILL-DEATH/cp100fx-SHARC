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

/* [tap][input][output] -> padded [output_pair][tap][input][lane][guard pair]. */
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
                const unsigned int dst = pair * (taps * 16u + 2u) + (tap * 8u + input) * 2u;
                packed[dst] = source[src];
                packed[dst + 1u] = source[src + 1u];
            }
    for (pair = 0u; pair < 4u; ++pair) {
        const unsigned int guard = pair * (taps * 16u + 2u) + taps * 16u;
        packed[guard] = 0.0f;
        packed[guard + 1u] = 0.0f;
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
                const unsigned int wb = pair * (taps * 16u + 2u) + (tap * 8u + input) * 2u;
                even += h * pair_weights[wb];
                odd += h * pair_weights[wb + 1u];
            }
        output[pair * 2u] = even;
        output[pair * 2u + 1u] = odd;
    }
    return 0;
}

/* Iteration 4: hand-scheduled SIMD MAC for one adjacent output pair. */
int nam_a2_simd_pair_asm_conv2(const float NAM_A2_DM *history,
                              const float NAM_A2_PM *pair_weights,
                              const float NAM_A2_DM *bias,
                              float NAM_A2_DM *output,
                              unsigned int taps)
{
    if (history == 0 || pair_weights == 0 || bias == 0 || output == 0 ||
        (taps != 6u && taps != 15u)) return -1;
#if defined(NAM_A2_SIMD_HOST_TEST)
    {
        unsigned int n;
        float even = bias[0], odd = bias[1];
        for (n = 0u; n < taps * 8u; ++n) {
            const float h = history[n];
            even += h * pair_weights[n * 2u];
            odd += h * pair_weights[n * 2u + 1u];
        }
        output[0] = even;
        output[1] = odd;
    }
#else
    {
        unsigned int count = taps * 8u;
        /*
         * I1 + BDCST1 broadcasts each history word to both PEs.
         * I13 reads interleaved PEx/PEy coefficients from PM.
         * I4 loads the adjacent DM bias pair; I0 stores the output pair.
         * The pipelined loop follows the HX schedule: each DO iteration
         * issues a product and accumulates the previous product; a standalone
         * add after DO drains the final product without another speculative load.
         */
        /* PEYEN/BDCST1 symbols are defined by the ADSP-21489 device header. */
        asm("#include <def21489.h>");
        asm volatile (
            "R2 = MODE1;\n"
            "M1 = 1; M4 = 2; M14 = 2;\n"
            "BIT SET MODE1 PEYEN | BDCST1;\n"
            "NOP;\n"
            "F8 = DM(I4,M4);\n"
            "F0 = DM(I1,M1), F4 = PM(I13,M14);\n"
            "F12 = F0 - F0;\n"
            "LCNTR = R1, DO .Lnam_pair_asm_mac UNTIL LCE;\n"
            ".Lnam_pair_asm_mac: F12 = F0 * F4, F8 = F8 + F12, "
                "F0 = DM(I1,M1), F4 = PM(I13,M14);\n"
            "F8 = F8 + F12;\n"
            "DM(I0,M4) = F8;\n"
            "MODE1 = R2;\n"
            "NOP;\n"
            :
            : "#i1"(history), "#i13"(pair_weights),
              "#i4"(bias), "#i0"(output), "#r1"(count)
            : "r2", "f0", "f4", "f8", "f12",
              "s0", "s4", "s8", "s12",
              "m1", "m4", "m14", "lcntr", "astat", "memory"
        );
    }
#endif
    return 0;
}

/*
 * Four independent adjacent-channel pairs cover one complete 8-channel
 * convolution position. Each call uses both PEx and PEy; pairs are scheduled
 * sequentially so the kernel has no cross-pair dependency.
 *
 * The target bias vector is DM-resident, while pair weights remain PM-resident.
 */
int nam_a2_simd_pair_asm_conv8(const float NAM_A2_DM *history,
                              const float NAM_A2_PM *pair_weights,
                              const float NAM_A2_DM *bias,
                              float NAM_A2_DM *output,
                              unsigned int taps)
{
    unsigned int pair;
    if (history == 0 || pair_weights == 0 || bias == 0 || output == 0 ||
        (taps != 6u && taps != 15u)) return -1;

    for (pair = 0u; pair < 4u; ++pair) {
        const unsigned int pair_offset = pair * (taps * 16u + 2u);
        const unsigned int channel_offset = pair * 2u;
        const int status = nam_a2_simd_pair_asm_conv2(
            history, pair_weights + pair_offset,
            bias + channel_offset, output + channel_offset, taps);
        if (status != 0) return status;
    }
    return 0;
}


/* Ring-aware PE-pair MAC: exactly eight DM/PM reads, no look-ahead. */

static void nam_a2_simd_pair_asm_ring_mac8(
    const float NAM_A2_DM *history_column,
    const float NAM_A2_PM *pair_weights,
    float NAM_A2_DM *accumulator)
{
#if defined(NAM_A2_SIMD_HOST_TEST)
    unsigned int i;
    for (i = 0u; i < 8u; ++i) {
        const float h = history_column[i];
        accumulator[0] += h * pair_weights[i * 2u];
        accumulator[1] += h * pair_weights[i * 2u + 1u];
    }
#else
    {
        unsigned int count = 7u;
        /*
         * Prime one value, then run seven pipelined iterations. The final
         * product is drained outside DO, preventing a ninth speculative
         * read beyond the current eight-word ring column.
         */
        asm("#include <def21489.h>");
        asm volatile (
            "R2 = MODE1;\n"
            "M1 = 1; M4 = 2; M14 = 2;\n"
            "BIT SET MODE1 PEYEN | BDCST1;\n"
            "NOP;\n"
            "F8 = DM(I4,M4);\n"
            "F0 = DM(I1,M1), F4 = PM(I13,M14);\n"
            "F12 = F0 - F0;\n"
            "LCNTR = R1, DO .Lnam_ring_mac8 UNTIL LCE;\n"
            ".Lnam_ring_mac8: F12 = F0 * F4, F8 = F8 + F12, "
                "F0 = DM(I1,M1), F4 = PM(I13,M14);\n"
            "F8 = F8 + F12;\n"
            "F12 = F0 * F4;\n"
            "F8 = F8 + F12;\n"
            "DM(I0,M4) = F8;\n"
            "MODE1 = R2;\n"
            "NOP;\n"
            :
            : "#i1"(history_column), "#i13"(pair_weights),
              "#i4"(accumulator), "#i0"(accumulator), "#r1"(count)
            : "r2", "f0", "f4", "f8", "f12",
              "s0", "s4", "s8", "s12",
              "m1", "m4", "m14", "lcntr", "astat", "memory"
        );
    }
#endif
}

int nam_a2_simd_pair_asm_ring_conv8(
    const float NAM_A2_DM *history,
    unsigned int history_length,
    unsigned int start_column,
    unsigned int dilation,
    const float NAM_A2_PM *pair_weights,
    const float NAM_A2_DM *bias,
    float NAM_A2_DM *output,
    unsigned int taps)
{
    unsigned int pair, tap, column;
    const unsigned int pair_stride = taps * 16u + 2u;
    if (history == 0 || pair_weights == 0 || bias == 0 || output == 0 ||
        (taps != 6u && taps != 15u) || dilation == 0u ||
        history_length == 0u || start_column >= history_length ||
        history_length <= (taps - 1u) * dilation)
        return -1;

    for (pair = 0u; pair < 4u; ++pair) {
        float NAM_A2_DM *accumulator = output + pair * 2u;
        accumulator[0] = bias[pair * 2u];
        accumulator[1] = bias[pair * 2u + 1u];
        column = start_column;
        for (tap = 0u; tap < taps; ++tap) {
            nam_a2_simd_pair_asm_ring_mac8(
                history + column * 8u,
                pair_weights + pair * pair_stride + tap * 16u,
                accumulator);
            column += dilation;
            if (column >= history_length) column -= history_length;
        }
    }
    return 0;
}
