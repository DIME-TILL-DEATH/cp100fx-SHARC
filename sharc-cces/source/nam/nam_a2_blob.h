#ifndef NAM_A2_BLOB_H
#define NAM_A2_BLOB_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define NAM_A2_BLOB_HEADER_SIZE 32u
#define NAM_A2_BLOB_VERSION 1u
#define NAM_A2_BLOB_ARCH_A2_WAVENET 1u
#define NAM_A2_BLOB_SAMPLE_RATE 48000u

typedef struct
{
    uint16_t channels;
    uint32_t sample_rate;
    uint32_t weight_count;
    uint32_t payload_bytes;
    uint32_t payload_crc32;
    const uint8_t *payload;
} nam_a2_blob_info;

enum
{
    NAM_A2_BLOB_OK = 0,
    NAM_A2_BLOB_E_ARGUMENT = -1,
    NAM_A2_BLOB_E_TRUNCATED = -2,
    NAM_A2_BLOB_E_FORMAT = -3,
    NAM_A2_BLOB_E_UNSUPPORTED = -4,
    NAM_A2_BLOB_E_CRC = -5,
    NAM_A2_BLOB_E_CAPACITY = -6
};

/* CRC-32/ISO-HDLC, matching Python zlib.crc32(). */
uint32_t nam_a2_blob_crc32(const uint8_t *data, size_t size);

/* Validate header, exact size, architecture, dimensions and payload checksum. */
int nam_a2_blob_inspect(const uint8_t *blob,
                        size_t blob_size,
                        nam_a2_blob_info *info);

/*
 * Validate and decode the little-endian float32 payload into caller-owned
 * aligned storage. No allocation, I/O or dynamic memory is used.
 */
int nam_a2_blob_load(const uint8_t *blob,
                     size_t blob_size,
                     float *weights,
                     size_t weight_capacity,
                     nam_a2_blob_info *info);

#ifdef __cplusplus
}
#endif

#endif
