#include "nam_a2_blob.h"

#include <string.h>

static uint16_t read_u16_le(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t read_u32_le(const uint8_t *p)
{
    return (uint32_t)p[0] |
           ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

uint32_t nam_a2_blob_crc32(const uint8_t *data, size_t size)
{
    uint32_t crc = 0xFFFFFFFFu;
    size_t i;
    unsigned int bit;

    if (data == 0 && size != 0u)
        return 0u;

    for (i = 0u; i < size; ++i)
    {
        crc ^= (uint32_t)data[i];
        for (bit = 0u; bit < 8u; ++bit)
            crc = (crc >> 1) ^ ((crc & 1u) ? 0xEDB88320u : 0u);
    }

    return crc ^ 0xFFFFFFFFu;
}

int nam_a2_blob_inspect(const uint8_t *blob,
                        size_t blob_size,
                        nam_a2_blob_info *info)
{
    uint16_t version;
    uint16_t header_size;
    uint16_t architecture;
    uint16_t channels;
    uint32_t sample_rate;
    uint32_t weight_count;
    uint32_t payload_bytes;
    uint32_t payload_crc;
    uint32_t expected_weights;

    if (blob == 0 || info == 0)
        return NAM_A2_BLOB_E_ARGUMENT;

    if (blob_size < NAM_A2_BLOB_HEADER_SIZE)
        return NAM_A2_BLOB_E_TRUNCATED;

    if (blob[0] != (uint8_t)'C' || blob[1] != (uint8_t)'P' ||
        blob[2] != (uint8_t)'N' || blob[3] != (uint8_t)'2')
        return NAM_A2_BLOB_E_FORMAT;

    version = read_u16_le(blob + 4u);
    header_size = read_u16_le(blob + 6u);
    architecture = read_u16_le(blob + 8u);
    channels = read_u16_le(blob + 10u);
    sample_rate = read_u32_le(blob + 12u);
    weight_count = read_u32_le(blob + 16u);
    payload_bytes = read_u32_le(blob + 20u);
    payload_crc = read_u32_le(blob + 24u);

    if (version != NAM_A2_BLOB_VERSION ||
        header_size != NAM_A2_BLOB_HEADER_SIZE ||
        read_u32_le(blob + 28u) != 0u)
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
        payload_bytes != weight_count * 4u)
        return NAM_A2_BLOB_E_FORMAT;

    if ((size_t)payload_bytes > blob_size - NAM_A2_BLOB_HEADER_SIZE ||
        blob_size != NAM_A2_BLOB_HEADER_SIZE + (size_t)payload_bytes)
        return NAM_A2_BLOB_E_TRUNCATED;

    if (nam_a2_blob_crc32(blob + NAM_A2_BLOB_HEADER_SIZE,
                          (size_t)payload_bytes) != payload_crc)
        return NAM_A2_BLOB_E_CRC;

    info->channels = channels;
    info->sample_rate = sample_rate;
    info->weight_count = weight_count;
    info->payload_bytes = payload_bytes;
    info->payload_crc32 = payload_crc;
    info->payload = blob + NAM_A2_BLOB_HEADER_SIZE;
    return NAM_A2_BLOB_OK;
}

int nam_a2_blob_load(const uint8_t *blob,
                     size_t blob_size,
                     float *weights,
                     size_t weight_capacity,
                     nam_a2_blob_info *info)
{
    nam_a2_blob_info parsed;
    uint32_t i;
    int status;

    if (weights == 0)
        return NAM_A2_BLOB_E_ARGUMENT;

    status = nam_a2_blob_inspect(blob, blob_size, &parsed);
    if (status != NAM_A2_BLOB_OK)
        return status;

    if (weight_capacity < (size_t)parsed.weight_count)
        return NAM_A2_BLOB_E_CAPACITY;

    if (sizeof(float) != 4u)
        return NAM_A2_BLOB_E_UNSUPPORTED;

    for (i = 0u; i < parsed.weight_count; ++i)
    {
        const uint8_t *p = parsed.payload + (size_t)i * 4u;
        const uint32_t bits = read_u32_le(p);
        memcpy(&weights[i], &bits, sizeof(bits));
    }

    if (info != 0)
        *info = parsed;

    return NAM_A2_BLOB_OK;
}
