#ifndef CONTROL_OCTETS_H
#define CONTROL_OCTETS_H
/* SHARC DMA stores each octet in a separate word. */
static inline unsigned int get16(const volatile unsigned int *p)
{
    return p[0] | (p[1] << 8);
}

static inline unsigned int get32(const volatile unsigned int *p)
{
    return get16(p) | (get16(p + 2) << 16);
}

static inline void put16(volatile unsigned int *p, unsigned int x)
{
    p[0] = x & 255u;
    p[1] = (x >> 8) & 255u;
}

static inline void put32(volatile unsigned int *p, unsigned int x)
{
    put16(p, x);
    put16(p + 2, x >> 16);
}

#endif
