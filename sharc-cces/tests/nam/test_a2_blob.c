#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../source/modules/nam/reference/nam_a2_blob.h"

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr); return 1; \
} } while (0)

static uint32_t float_word(float value)
{
    union
    {
        float value;
        uint32_t word;
    } bits;
    bits.value = value;
    return bits.word;
}

static uint32_t *make_blob(uint32_t channels, size_t *word_count)
{
    const uint32_t count = channels == 3u ? 1871u : 12146u;
    uint32_t *blob;
    uint32_t i;

    *word_count = NAM_A2_BLOB_HEADER_WORDS + (size_t)count;
    blob = (uint32_t *)calloc(*word_count, sizeof(uint32_t));
    if (blob == 0)
        return 0;

    blob[0] = NAM_A2_BLOB_MAGIC_WORD;
    blob[1] = NAM_A2_BLOB_VERSION;
    blob[2] = NAM_A2_BLOB_HEADER_OCTETS;
    blob[3] = NAM_A2_BLOB_ARCH_A2_WAVENET;
    blob[4] = channels;
    blob[5] = NAM_A2_BLOB_SAMPLE_RATE;
    blob[6] = count;
    blob[7] = count * 4u;
    blob[9] = 0u;

    for (i = 0u; i < count; ++i)
        blob[NAM_A2_BLOB_HEADER_WORDS + i] = float_word((float)i * 0.001f);

    blob[8] = nam_a2_blob_crc32_words(
        blob + NAM_A2_BLOB_HEADER_WORDS, (size_t)count);
    return blob;
}

static int test_variant(uint32_t channels)
{
    size_t blob_words;
    uint32_t count = channels == 3u ? 1871u : 12146u;
    uint32_t *blob = make_blob(channels, &blob_words);
    float *weights = (float *)calloc(count, sizeof(float));
    nam_a2_blob_info info;
    uint32_t i;

    CHECK(blob != 0 && weights != 0);
    CHECK(nam_a2_blob_inspect_words(blob, blob_words, &info) == NAM_A2_BLOB_OK);
    CHECK(info.channels == channels);
    CHECK(info.sample_rate == 48000u);
    CHECK(info.weight_count == count);
    CHECK(info.payload_octets == count * 4u);
    CHECK(nam_a2_blob_load_words(blob, blob_words, weights, count, &info) ==
          NAM_A2_BLOB_OK);
    for (i = 0u; i < count; ++i)
        CHECK(weights[i] == (float)i * 0.001f);

    for (i = 0u; i < count; ++i)
        weights[i] = 123.0f;
    CHECK(nam_a2_blob_load_words(blob, blob_words, weights, count - 1u, 0) ==
          NAM_A2_BLOB_E_CAPACITY);
    for (i = 0u; i < count; ++i)
        CHECK(weights[i] == 123.0f);

    CHECK(nam_a2_blob_inspect_words(blob, blob_words - 1u, &info) ==
          NAM_A2_BLOB_E_TRUNCATED);
    CHECK(nam_a2_blob_inspect_words(blob, blob_words + 1u, &info) ==
          NAM_A2_BLOB_E_FORMAT);

    blob[0] ^= 1u;
    CHECK(nam_a2_blob_inspect_words(blob, blob_words, &info) ==
          NAM_A2_BLOB_E_FORMAT);
    blob[0] ^= 1u;

    blob[1] = 2u;
    CHECK(nam_a2_blob_inspect_words(blob, blob_words, &info) ==
          NAM_A2_BLOB_E_FORMAT);
    blob[1] = NAM_A2_BLOB_VERSION;

    blob[2] = 36u;
    CHECK(nam_a2_blob_inspect_words(blob, blob_words, &info) ==
          NAM_A2_BLOB_E_FORMAT);
    blob[2] = NAM_A2_BLOB_HEADER_OCTETS;

    blob[4] = 4u;
    CHECK(nam_a2_blob_inspect_words(blob, blob_words, &info) ==
          NAM_A2_BLOB_E_UNSUPPORTED);
    blob[4] = channels;

    blob[5] = 44100u;
    CHECK(nam_a2_blob_inspect_words(blob, blob_words, &info) ==
          NAM_A2_BLOB_E_UNSUPPORTED);
    blob[5] = NAM_A2_BLOB_SAMPLE_RATE;

    blob[3] = 2u;
    CHECK(nam_a2_blob_inspect_words(blob, blob_words, &info) ==
          NAM_A2_BLOB_E_UNSUPPORTED);
    blob[3] = NAM_A2_BLOB_ARCH_A2_WAVENET;

    blob[7] -= 4u;
    CHECK(nam_a2_blob_inspect_words(blob, blob_words, &info) ==
          NAM_A2_BLOB_E_FORMAT);
    blob[7] += 4u;

    blob[9] = 1u;
    CHECK(nam_a2_blob_inspect_words(blob, blob_words, &info) ==
          NAM_A2_BLOB_E_FORMAT);
    blob[9] = 0u;

    blob[NAM_A2_BLOB_HEADER_WORDS + 17u] ^= 1u;
    CHECK(nam_a2_blob_inspect_words(blob, blob_words, &info) ==
          NAM_A2_BLOB_E_CRC);

    free(weights);
    free(blob);
    return 0;
}

int main(void)
{
    CHECK(nam_a2_blob_crc32_words((const uint32_t *)0, 0u) == 0u);
    CHECK(test_variant(3u) == 0);
    CHECK(test_variant(8u) == 0);
    puts("A2 N2 word-oriented loader tests passed");
    return 0;
}
