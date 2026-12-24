#ifndef NAM_A2_BLOB_H
#define NAM_A2_BLOB_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * N2 v1 is a 40-octet host file header. On ADSP-21489 it is represented as
 * ten 32-bit addressable words; every API count below is in 32-bit words.
 */
#define NAM_A2_BLOB_HEADER_WORDS 10u
#define NAM_A2_BLOB_HEADER_OCTETS 40u
#define NAM_A2_BLOB_VERSION 1u
#define NAM_A2_BLOB_ARCH_A2_WAVENET 1u
#define NAM_A2_BLOB_SAMPLE_RATE 48000u
#define NAM_A2_BLOB_MAGIC_WORD 0x324E5043u /* octets "CPN2" in little-endian order */

typedef struct
{
    uint32_t channels;
    uint32_t sample_rate;
    uint32_t weight_count;
    uint32_t payload_octets;
    uint32_t payload_crc32;
    const uint32_t *payload_words;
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

/*
 * CRC-32/ISO-HDLC over each 32-bit word serialized low octet first.
 * word_count is a count of 32-bit words, not C bytes.
 */
uint32_t nam_a2_blob_crc32_words(const uint32_t *words, size_t word_count);

/*
 * Inspect a complete N2 v1 object represented as 32-bit words:
 * words[0] is the magic; words[1..9] are header fields; payload starts at 10.
 * word_count is measured in 32-bit words.
 */
int nam_a2_blob_inspect_words(const uint32_t *blob_words,
                              size_t word_count,
                              nam_a2_blob_info *info);

/* Decode payload words as IEEE-754 binary32 into caller-owned float storage. */
int nam_a2_blob_load_words(const uint32_t *blob_words,
                           size_t word_count,
                           float *weights,
                           size_t weight_capacity,
                           nam_a2_blob_info *info);

#ifdef __cplusplus
}
#endif

#endif
