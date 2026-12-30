/* N2P1 word-addressed loader derived from the validated isolated harness.
 * Requires reserved hot pools and a separate, non-overlapping image buffer.
 * Caller must prevent inference during load and call nam_reset_c() before use.
 * Standalone baked listening mode uses this loader before DMA;
 * runtime activation uses bounded foreground slices with audio IRQs enabled.
 */
#include "nam_pipeline_loader.h"
#include "../../../memory/sdram.h"
#include "nam_profile_mode.h"

/* Host regression supplies arrays for the SHARC word address space. */
#ifndef NAM_DM_AT
#define NAM_DM_AT(address) ((volatile unsigned long dm *)(address))
#endif

#if !CP100FX_NAM_PROFILE
#include "nam_profile_layout.h"
#endif

#define MODEL 0xC0100ul
#define HEAD (MODEL+568ul)
#define SEGMENTS 25u
#define RINGS 25u
#define HEADER 7u
#define MAGIC 0x3150324Eul

typedef struct { unsigned long base, count, offset; } range_t;
/* Only this object may be placed off chip. The raw view is for the
 * destructive power-up test, before a transport can obtain the buffer. */
typedef struct {
    unsigned long image[NAM_N2P1_WORDS];
    range_t ranges[SEGMENTS+RINGS];
} workspace_t;

#if CP100FX_STAGE_EXTERNAL
#pragma section("nam_ext", NO_INIT)
#else
#pragma section("nam_int", NO_INIT)
#endif
union {
    workspace_t data;
    unsigned long raw[sizeof(workspace_t)/sizeof(unsigned long)];
} nam_workspace;

static int memory_ready;

void nam_pipeline_memory_init(void)
{
    memory_ready = 0;
#if CP100FX_STAGE_EXTERNAL
    if (cp100fx_sdram_init(nam_workspace.raw,
            sizeof(nam_workspace.raw)/sizeof(unsigned long)) != 0)
        return;
#endif
    nam_workspace.data.image[0] = 0ul;
    memory_ready = 1;
}

unsigned long dm *nam_pipeline_staging(void)
{
    return memory_ready ? nam_workspace.data.image : 0;
}

static const unsigned int kernels[23] = {
    6,6,6,6,6,6,6,6,6,6,6,6,6,6,15,15,6,6,6,6,6,6,6
};
static const unsigned int dilations[23] = {
    1,3,7,17,41,101,239,1,3,7,17,41,101,239,1,13,1,3,7,17,41,101,239
};

static int nam_hot_pool_id(unsigned long a, unsigned long n)
{
    if (!n || (a & 1ul) || (n & 1ul)) return -1;
    if (a >= 0xB2000ul && a < 0xBA000ul && n <= 0xBA000ul-a) return 1;
    if (a >= 0xE0000ul && a < 0xE8000ul && n <= 0xE8000ul-a) return 3;
    return -1;
}

static unsigned long extend_crc(unsigned long crc, const unsigned long dm *p, unsigned long n)
{
    unsigned long w;
    unsigned int j, b;
    while (n--) {
        w = *p++;
        for (j=0; j<4; ++j) {
            crc ^= w & 255ul;
            w >>= 8;
            for (b=0; b<8; ++b)
                crc = (crc >> 1) ^ ((crc & 1ul) ? 0xedb88320ul : 0ul);
        }
    }
    return crc;
}

static unsigned long crc_words(const unsigned long dm *p, unsigned long n)
{
    return extend_crc(0xfffffffful, p, n) ^ 0xfffffffful;
}

static int validate_image(const unsigned long dm *image, unsigned long words, int check_crc)
{
    unsigned long pos=HEADER, a, n, offset, i, j;
    const unsigned long dm *table;
    range_t *ranges = nam_workspace.data.ranges;
    if (!memory_ready || image != nam_workspace.data.image ||
        words != NAM_N2P1_WORDS || image[0]!=MAGIC || image[1]!=1ul ||
        image[2]!=MODEL || image[3]!=SEGMENTS || image[4]!=RINGS ||
        (image[5]&3ul) || image[5]/4ul!=words-HEADER)
        return 1;
    if (check_crc && crc_words(image+HEADER,words-HEADER)!=image[6]) return 2;
    /* Parse and validate every range before touching target memory. */
    for (i=0;i<SEGMENTS+RINGS;++i) {
        if (pos>words || words-pos<2ul) return 3;
        a=image[pos++]; n=image[pos++];
        offset=pos;
        if (i<SEGMENTS) {
            if (n>words-pos) return 3;
            pos+=n;
        }
        if (i==0) {
            if (a!=MODEL || n!=568ul) return 4;
        } else if (i==SEGMENTS) {
            if (a!=HEAD || n!=128ul) return 4;
        } else if (nam_hot_pool_id(a,n)<0) return 4;
        ranges[i].base=a; ranges[i].count=n; ranges[i].offset=offset;
        for (j=0;j<i;++j)
            if (a<ranges[j].base+ranges[j].count && ranges[j].base<a+n)
                return 5;
    }
    if (pos!=words) return 3;
    table=image+HEADER+2u; /* first segment follows its address and count */
    if (table[0]!=8ul || table[1]!=23ul || table[2]!=MODEL+11ul ||
        table[3]!=ranges[1].base || table[4]!=ranges[1].base+8ul ||
        table[6]!=HEAD || table[7]!=128ul || table[8]!=HEAD ||
        ranges[1].count!=138ul) return 6;
    for (i=0;i<24ul;++i) {
        const range_t *ring=&ranges[SEGMENTS+1ul+i];
        const unsigned long dm *desc=table+11ul+24ul*i;
        unsigned long k=i<23ul?kernels[i]:1ul;
        unsigned long d=i<23ul?dilations[i]:1ul;
        if (ring->count!=((k-1ul)*d+1ul)*8ul ||
            desc[0]!=ring->base || desc[1]!=ring->count ||
            desc[2]!=2ul+(k-1ul)*(d-1ul)*8ul || desc[3]!=ring->base)
            return 7;
        if (i<23ul) {
            const range_t *w=&ranges[2ul+i];
            if (desc[5]!=8ul*k || desc[6]!=(0xfffffffful-8ul*k) ||
                desc[7]!=w->base || w->count!=64ul*k+80ul+(i==22ul?2ul:0ul) ||
                nam_hot_pool_id(ring->base,ring->count)==nam_hot_pool_id(w->base,w->count))
                return 8;
        }
    }
    return 0;
}

/* The image already contains all initial ring cursors. Restoring its
 * validated descriptors and zeroing the rings is equivalent to _nam_reset
 * without holding off SPORT while clearing the two hot memory pools. */
static int install_range(unsigned int index, unsigned long *done, unsigned long limit)
{
    const range_t *r = &nam_workspace.data.ranges[index];
    unsigned long a = r->base, n = r->count, offset = r->offset;
    unsigned long i = *done;
    volatile unsigned long dm *dst;
    if (i >= n) return -1;
    if (index == 0) {
        if (a != MODEL || n != 568ul) return -1;
    } else if (index == SEGMENTS) {
        if (a != HEAD || n != 128ul) return -1;
    } else if (nam_hot_pool_id(a, n) < 0) return -1;
    dst = NAM_DM_AT(a);
    if (index < SEGMENTS) {
        const unsigned long dm *image = nam_workspace.data.image;
        if (offset > NAM_N2P1_WORDS || n > NAM_N2P1_WORDS - offset) return -1;
        while (i < n && limit--) { dst[i] = image[offset+i]; ++i; }
    } else {
        while (i < n && limit--) dst[i++] = 0;
    }
    *done = i;
    return i == n;
}

static int nam_pipeline_load_raw(const unsigned long dm *image, unsigned long words)
{
    unsigned int i;
    int result = validate_image(image, words, 1);
    if (result) return result;
    for (i = 0; i < SEGMENTS; ++i) {
        unsigned long done = 0;
        if (install_range(i, &done, words) != 1) return 9;
    }
    /* Baked startup uses the existing ASM reset with DMA stopped. */
    return 0;
}

#if !CP100FX_NAM_PROFILE
static struct {
    unsigned long object_crc, payload_crc, expected_crc, cursor;
    unsigned int range;
    int verified;
} update;

void nam_verify_begin(unsigned long object_crc)
{
    update.verified = 0;
    update.expected_crc = object_crc;
    update.object_crc = update.payload_crc = 0xfffffffful;
    update.cursor = 0;
}

int nam_verify_step(void)
{
    const unsigned long dm *image = nam_pipeline_staging();
    unsigned long pos = update.cursor, count = NAM_N2P1_WORDS - pos;
    if (!image || update.verified) return -1;
    if (count) {
        /* Re-read staging. The wire CRC includes the seven header words,
         * the N2P1 CRC covers only the payload. */
        if (!pos) count = HEADER;
        else if (count > 16ul) count = 16ul;
        update.object_crc = extend_crc(update.object_crc, image + pos, count);
        if (pos) update.payload_crc = extend_crc(update.payload_crc, image + pos, count);
        update.cursor += count;
        return 0;
    }
    if ((update.object_crc ^ 0xfffffffful) != update.expected_crc ||
        (update.payload_crc ^ 0xfffffffful) != image[6] ||
        validate_image(image, NAM_N2P1_WORDS, 0)) return -1;
    update.verified = 1;
    update.range = 0;
    update.cursor = 0;
    return 1;
}

int nam_install_step(void)
{
    int result;
    if (!update.verified) return -1;
    if (update.range == SEGMENTS + RINGS) {
        update.verified = 0;
        nam_profile_prepare(1);
        return 1;
    }
    result = install_range(update.range, &update.cursor, 128ul);
    if (result < 0) { update.verified = 0; return -1; }
    if (result) {
        ++update.range;
        update.cursor = 0;
    }
    return 0;
}
#endif

int nam_pipeline_load(const unsigned long dm *image, unsigned long words)
{
    int result = nam_pipeline_load_raw(image, words);
#if !CP100FX_NAM_PROFILE
    /* Normal builds have only the folded kernel. Transform the freshly
     * copied SRAM layout once, never the canonical staging image. */
    if (!result)
        nam_profile_prepare(1);
#endif
    return result;
}
