/* Isolated N2P1 word-addressed loader. Not a production SPI loader. */
#include "nam_pipeline_loader.h"

#define MODEL 0xC0100ul
#define HEAD (MODEL+568ul)
#define SEGMENTS 25u
#define RINGS 25u
#define HEADER 7u
#define MAGIC 0x3150324Eul

typedef struct { unsigned long base, count, offset; } range_t;
static range_t ranges[SEGMENTS+RINGS];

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

static unsigned long crc_words(const unsigned long dm *p, unsigned long n)
{
    unsigned long crc = 0xfffffffful, w;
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
    return crc ^ 0xfffffffful;
}

int nam_pipeline_load(const unsigned long dm *image, unsigned long words)
{
    unsigned long pos=HEADER, a, n, offset, i, j;
    const unsigned long dm *table;
    if (!image || words < HEADER || image[0]!=MAGIC || image[1]!=1ul ||
        image[2]!=MODEL || image[3]!=SEGMENTS || image[4]!=RINGS ||
        (image[5]&3ul) || image[5]/4ul!=words-HEADER)
        return 1;
    if (crc_words(image+HEADER,words-HEADER)!=image[6]) return 2;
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
    table=image+ranges[0].offset;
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
            if (desc[5]!=8ul*k || desc[6]!=(0ul-(8ul*k+1ul)) ||
                desc[7]!=w->base || w->count!=64ul*k+80ul+(i==22ul?2ul:0ul) ||
                nam_hot_pool_id(ring->base,ring->count)==nam_hot_pool_id(w->base,w->count))
                return 8;
        }
    }
    for (i=0;i<SEGMENTS;++i) {
        volatile unsigned long dm *dst=(volatile unsigned long dm *)ranges[i].base;
        for (j=0;j<ranges[i].count;++j) dst[j]=image[ranges[i].offset+j];
    }
    /* Poison rings so the reset test actually proves clearing. */
    for (i=SEGMENTS;i<SEGMENTS+RINGS;++i) {
        volatile unsigned long dm *dst=(volatile unsigned long dm *)ranges[i].base;
        for (j=0;j<ranges[i].count;++j) dst[j]=0x3f800000ul;
    }
    return 0;
}

int nam_pipeline_check_reset(void)
{
    unsigned long i,j;
    const volatile unsigned long dm *model=(const volatile unsigned long dm *)MODEL;
    if (model[8]!=HEAD) return 1;
    for (i=0;i<24ul;++i)
        if (model[11ul+24ul*i+3ul]!=ranges[SEGMENTS+1ul+i].base)
            return 2;
    for (i=SEGMENTS;i<SEGMENTS+RINGS;++i) {
        const volatile unsigned long dm *p=(const volatile unsigned long dm *)ranges[i].base;
        for (j=0;j<ranges[i].count;++j) if (p[j]!=0ul) return 3;
    }
    return 0;
}
