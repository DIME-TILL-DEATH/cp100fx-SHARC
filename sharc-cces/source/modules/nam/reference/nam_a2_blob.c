#include "nam_a2_blob.h"

#include <limits.h>

static uint32_t crc32_octet(uint32_t crc, uint32_t octet)
{
    unsigned int bit;
    crc ^= octet & 0xFFu;
    for (bit = 0u; bit < 8u; ++bit)
        crc = (crc >> 1) ^ ((crc & 1u) ? 0xEDB88320u : 0u);
    return crc;
}

uint32_t nam_a2_blob_crc32_words(const uint32_t *words, size_t word_count)
{
    uint32_t crc = 0xFFFFFFFFu;
    size_t i;

    if (words == 0 && word_count != 0u)
        return 0u;

    for (i = 0u; i < word_count; ++i)
    {
        const uint32_t word = words[i];
        crc = crc32_octet(crc, word);
        crc = crc32_octet(crc, word >> 8);
        crc = crc32_octet(crc, word >> 16);
        crc = crc32_octet(crc, word >> 24);
    }

    return crc ^ 0xFFFFFFFFu;
}

int nam_a2_blob_inspect_words(const uint32_t *blob_words,
                              size_t word_count,
                              nam_a2_blob_info *info)
{
    uint32_t version;
    uint32_t header_octets;
    uint32_t architecture;
    uint32_t channels;
    uint32_t sample_rate;
    uint32_t weight_count;
    uint32_t payload_octets;
    uint32_t payload_crc;
    uint32_t expected_weights;
    size_t expected_total_words;

    if (blob_words == 0 || info == 0)
        return NAM_A2_BLOB_E_ARGUMENT;

    if (word_count < NAM_A2_BLOB_HEADER_WORDS)
        return NAM_A2_BLOB_E_TRUNCATED;

    if (blob_words[0] != NAM_A2_BLOB_MAGIC_WORD)
        return NAM_A2_BLOB_E_FORMAT;

    version = blob_words[1];
    header_octets = blob_words[2];
    architecture = blob_words[3];
    channels = blob_words[4];
    sample_rate = blob_words[5];
    weight_count = blob_words[6];
    payload_octets = blob_words[7];
    payload_crc = blob_words[8];

    if (version != NAM_A2_BLOB_VERSION ||
        header_octets != NAM_A2_BLOB_HEADER_OCTETS ||
        blob_words[9] != 0u)
        return NAM_A2_BLOB_E_FORMAT;

    if (architecture != NAM_A2_BLOB_ARCH_A2_WAVENET ||
        sample_rate != NAM_A2_BLOB_SAMPLE_RATE)
        return NAM_A2_BLOB_E_UNSUPPORTED;

    if (channels == 3u)
        expected_weights = 1871u;
    else if (channels == 8u)
        expected_weights = 12146u;
    else
        return NAM_A2_BLOB_E_UNSUPPORTED;

    if (weight_count != expected_weights ||
        payload_octets != weight_count * 4u)
        return NAM_A2_BLOB_E_FORMAT;

    expected_total_words = NAM_A2_BLOB_HEADER_WORDS + (size_t)weight_count;
    if (word_count < expected_total_words)
        return NAM_A2_BLOB_E_TRUNCATED;
    if (word_count != expected_total_words)
        return NAM_A2_BLOB_E_FORMAT;

    if (nam_a2_blob_crc32_words(
            blob_words + NAM_A2_BLOB_HEADER_WORDS,
            (size_t)weight_count) != payload_crc)
        return NAM_A2_BLOB_E_CRC;

    info->channels = channels;
    info->sample_rate = sample_rate;
    info->weight_count = weight_count;
    info->payload_octets = payload_octets;
    info->payload_crc32 = payload_crc;
    info->payload_words = blob_words + NAM_A2_BLOB_HEADER_WORDS;
    return NAM_A2_BLOB_OK;
}

int nam_a2_blob_load_words(const uint32_t *blob_words,
                           size_t word_count,
                           float *weights,
                           size_t weight_capacity,
                           nam_a2_blob_info *info)
{
    nam_a2_blob_info parsed;
    uint32_t i;
    int status;

    if (weights == 0)
        return NAM_A2_BLOB_E_ARGUMENT;

    if (sizeof(float) * CHAR_BIT != 32u)
        return NAM_A2_BLOB_E_UNSUPPORTED;

    status = nam_a2_blob_inspect_words(blob_words, word_count, &parsed);
    if (status != NAM_A2_BLOB_OK)
        return status;

    if (weight_capacity < (size_t)parsed.weight_count)
        return NAM_A2_BLOB_E_CAPACITY;

    for (i = 0u; i < parsed.weight_count; ++i)
    {
        union
        {
            uint32_t word;
            float value;
        } bits;

        bits.word = parsed.payload_words[i];
        weights[i] = bits.value;
    }

    if (info != 0)
        *info = parsed;

    return NAM_A2_BLOB_OK;
}
