#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../source/nam/nam_a2_blob.h"

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr); return 1; \
} } while (0)

static void write_u16_le(uint8_t *p, uint16_t value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
}

static void write_u32_le(uint8_t *p, uint32_t value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
    p[2] = (uint8_t)(value >> 16);
    p[3] = (uint8_t)(value >> 24);
}

static void write_float_le(uint8_t *p, float value)
{
    uint32_t bits;
    memcpy(&bits, &value, sizeof(bits));
    write_u32_le(p, bits);
}

static int test_valid_lite_blob(void)
{
    const uint32_t count = 1871u;
    const size_t payload_size = (size_t)count * 4u;
    const size_t blob_size = NAM_A2_BLOB_HEADER_SIZE + payload_size;
    uint8_t *blob = (uint8_t *)calloc(blob_size, 1u);
    float *weights = (float *)calloc(count, sizeof(float));
    nam_a2_blob_info info;
    int status;

    CHECK(blob != 0 && weights != 0);
    blob[0] = 'C'; blob[1] = 'P'; blob[2] = 'N'; blob[3] = '2';
    write_u16_le(blob + 4u, NAM_A2_BLOB_VERSION);
    write_u16_le(blob + 6u, NAM_A2_BLOB_HEADER_SIZE);
    write_u16_le(blob + 8u, NAM_A2_BLOB_ARCH_A2_WAVENET);
    write_u16_le(blob + 10u, 3u);
    write_u32_le(blob + 12u, NAM_A2_BLOB_SAMPLE_RATE);
    write_u32_le(blob + 16u, count);
    write_u32_le(blob + 20u, (uint32_t)payload_size);
    write_float_le(blob + NAM_A2_BLOB_HEADER_SIZE, 1.25f);
    write_float_le(blob + NAM_A2_BLOB_HEADER_SIZE + (size_t)(count - 1u) * 4u, -0.5f);
    write_u32_le(blob + 24u,
                 nam_a2_blob_crc32(blob + NAM_A2_BLOB_HEADER_SIZE, payload_size));

    status = nam_a2_blob_load(blob, blob_size, weights, count, &info);
    CHECK(status == NAM_A2_BLOB_OK);
    CHECK(info.channels == 3u && info.weight_count == count);
    CHECK(weights[0] == 1.25f && weights[count - 1u] == -0.5f);

    CHECK(nam_a2_blob_load(blob, blob_size, weights, count - 1u, 0) ==
          NAM_A2_BLOB_E_CAPACITY);

    blob[NAM_A2_BLOB_HEADER_SIZE + 17u] ^= 0x01u;
    CHECK(nam_a2_blob_inspect(blob, blob_size, &info) == NAM_A2_BLOB_E_CRC);
    blob[NAM_A2_BLOB_HEADER_SIZE + 17u] ^= 0x01u;

    CHECK(nam_a2_blob_inspect(blob, blob_size - 1u, &info) ==
          NAM_A2_BLOB_E_TRUNCATED);
    blob[0] = 'X';
    CHECK(nam_a2_blob_inspect(blob, blob_size, &info) == NAM_A2_BLOB_E_FORMAT);

    free(weights);
    free(blob);
    return 0;
}

int main(void)
{
    CHECK(test_valid_lite_blob() == 0);
    puts("A2 binary container tests passed");
    return 0;
}
