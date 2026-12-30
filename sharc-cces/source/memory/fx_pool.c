#include "fx_pool.h"
#include "../config.h"
#include "../modules/nam/pipeline/nam_profile_mode.h"

#if !CP100FX_NAM_PROFILE && !CP100FX_NAM_AUDIO_TEST

/* Two float32 words per allocation quantum. Pointer member provides
 * natural host alignment; _LONG provides even word alignment on SHARC.
 * Current typed FX contexts require no greater alignment. These arrays
 * are raw backing storage only: the allocator never reads/writes their
 * contents. Module init owns initialization of the assigned extent. */
typedef union {
    float words[2];
    void *alignment;
} pool_cell_t;

#define CELLS(words) ((words) * sizeof(float) / sizeof(pool_cell_t))
typedef char pool_cell_size_check[sizeof(pool_cell_t) == 2u * sizeof(float) ? 1 : -1];

#pragma section("cp_fx_primary", NO_INIT)
#pragma align _LONG
static pool_cell_t primary[CELLS(CP100FX_FX_PRIMARY_WORDS)];
#pragma section("cp_fx_secondary", NO_INIT)
#pragma align _LONG
static pool_cell_t secondary[CELLS(CP100FX_FX_SECONDARY_WORDS)];

typedef struct {
    pool_cell_t *base;
    size_t count;
} region_t;

static const region_t regions[] = {
    {primary, sizeof primary / sizeof primary[0]},
    {secondary, sizeof secondary / sizeof secondary[0]}
};
#define REGION_COUNT (sizeof regions / sizeof regions[0])

/* Out-of-band metadata: no headers inside effect memory, no pointers to
 * freed state. Releasing an entry implicitly coalesces adjacent gaps. */
typedef struct {
    unsigned int owner, region;
    size_t start, count;
} extent_t;
static extent_t extents[CP100FX_FX_MAX_ALLOCATIONS];

typedef struct {
    unsigned int region;
    size_t start, count;
} gap_t;

static size_t cells(size_t size)
{
    return size / sizeof(pool_cell_t) + (size % sizeof(pool_cell_t) != 0u);
}

static extent_t *find_owner(unsigned int owner)
{
    unsigned int i;
    for (i = 0u; i < CP100FX_FX_MAX_ALLOCATIONS; ++i)
        if (extents[i].owner == owner) return &extents[i];
    return 0;
}

/* Walk actual allocated extents in address order without moving them.
 * Best-fit keeps the larger contiguous region available for large FX.
 * ignore is used only for preflight replacement. Bounded by descriptor
 * count, not the number of SRAM words or the audio block size. */
static gap_t find_gap(unsigned int ignore, size_t required, int largest)
{
    gap_t best = {0u, 0u, 0u};
    unsigned int region, i;

    for (region = 0u; region < REGION_COUNT; ++region) {
        size_t cursor = 0u;
        while (cursor < regions[region].count) {
            const extent_t *next = 0;
            size_t end = regions[region].count, length;
            for (i = 0u; i < CP100FX_FX_MAX_ALLOCATIONS; ++i) {
                const extent_t *e = &extents[i];
                if (e->owner && e->owner != ignore && e->region == region &&
                    e->start >= cursor && e->start < end) {
                    next = e;
                    end = e->start;
                }
            }

            length = end - cursor;
            if (length && length >= required &&
                (!best.count || (largest ? length > best.count : length < best.count))) {
                best.region = region;
                best.start = cursor;
                best.count = length;
            }

            if (!next) break;
            cursor = next->start + next->count;
        }
    }
    return best;
}

void cp100fx_fx_pool_init(void)
{
    unsigned int i;
    for (i = 0u; i < CP100FX_FX_MAX_ALLOCATIONS; ++i) extents[i].owner = 0u;
}

int cp100fx_fx_pool_can_replace(unsigned int owner, size_t size)
{
    if (!owner || !size || (!find_owner(owner) && !find_owner(0u))) return 0;
    return find_gap(owner, cells(size), 0).count != 0u;
}

void *cp100fx_fx_pool_allocate(unsigned int owner, size_t size)
{
    extent_t *e;
    gap_t gap;
    if (!owner || !size || find_owner(owner)) return 0;
    e = find_owner(0u);
    if (!e) return 0;

    gap = find_gap(0u, cells(size), 0);
    if (!gap.count) return 0;

    e->region = gap.region;
    e->start = gap.start;
    e->count = cells(size);
    e->owner = owner;
    return regions[e->region].base + e->start;
}

int cp100fx_fx_pool_release(unsigned int owner)
{
    extent_t *e;
    if (!owner) return 0;
    e = find_owner(owner);
    if (!e) return 0;

    e->owner = 0u;
    return 1;
}

void cp100fx_fx_pool_stats(cp100fx_fx_pool_stats_t *out)
{
    unsigned int i;
    if (!out) return;
    out->capacity = sizeof primary + sizeof secondary;
    out->used = 0u;
    out->allocations = 0u;
    for (i = 0u; i < CP100FX_FX_MAX_ALLOCATIONS; ++i)
        if (extents[i].owner) {
            out->used += extents[i].count * sizeof(pool_cell_t);
            ++out->allocations;
        }
    out->largest_free = find_gap(0u, 1u, 1).count * sizeof(pool_cell_t);
}

#else
/* Baked NAM and comparison profiles retain their previous memory budget. */
void cp100fx_fx_pool_init(void) {}
int cp100fx_fx_pool_can_replace(unsigned int owner, size_t size)
{ (void)owner; (void)size; return 0; }
void *cp100fx_fx_pool_allocate(unsigned int owner, size_t size)
{ (void)owner; (void)size; return 0; }
int cp100fx_fx_pool_release(unsigned int owner) { (void)owner; return 0; }
void cp100fx_fx_pool_stats(cp100fx_fx_pool_stats_t *out)
{
    if (out) {
        out->capacity = out->used = out->largest_free = 0u;
        out->allocations = 0u;
    }
}
#endif
