#include "sdram_pool.h"
#include "sdram.h"

volatile cp100fx_sdram_pool_stats_t cp100fx_sdram_pool_report;

#if CP100FX_STAGE_EXTERNAL
/* Only descriptors live in ordinary internal data, sorted by start.
 * Gaps coalesce implicitly on release. No heap, SDRAM metadata, payload
 * moves, clears, IRQ masking or allocation proportional to buffer size. */
typedef struct {
    unsigned int owner, start, words;
} extent_t;
typedef struct {
    unsigned int start, words;
} gap_t;
static extent_t extents[CP100FX_SDRAM_POOL_MAX_ALLOCATIONS];
static unsigned int count, capacity;
static unsigned long *base;

static unsigned int owner_index(unsigned int owner)
{
    unsigned int i;
    for (i = 0u; i < count; ++i)
        if (extents[i].owner == owner) break;
    return i;
}

static void consider(gap_t *best, unsigned int start, unsigned int words,
        unsigned int required, int largest)
{
    if (words && words >= required &&
            (!best->words || (largest ? words > best->words : words < best->words))) {
        best->start = start;
        best->words = words;
    }
}

static gap_t find_gap(unsigned int ignore, unsigned int required, int largest)
{
    gap_t best = {0u, 0u};
    unsigned int i, cursor = 0u;
    for (i = 0u; i < count; ++i) {
        const extent_t *e = &extents[i];
        if (e->owner == ignore) continue;
        consider(&best, cursor, e->start - cursor, required, largest);
        cursor = e->start + e->words;
    }
    consider(&best, cursor, capacity - cursor, required, largest);
    return best;
}

static unsigned int rounded(unsigned int words)
{
    /* Bound first to avoid overflow and reject zero. Capacity is even. */
    return words && words <= capacity ? (words + 1u) & ~1u : 0u;
}

static void publish(void)
{
    unsigned int i, used = 0u;
    for (i = 0u; i < count; ++i) used += extents[i].words;
    cp100fx_sdram_pool_report.capacity_words = capacity;
    cp100fx_sdram_pool_report.used_words = used;
    cp100fx_sdram_pool_report.free_words = capacity - used;
    cp100fx_sdram_pool_report.largest_free_words = find_gap(0u, 1u, 1).words;
    cp100fx_sdram_pool_report.allocations = count;
    if (used > cp100fx_sdram_pool_report.peak_used_words)
        cp100fx_sdram_pool_report.peak_used_words = used;
}

void cp100fx_sdram_pool_init(void)
{
    /* Qualified memory is normal caller-owned storage, not MMIO.
     * The destructive qualification driver uses volatile accesses. */
    base = (unsigned long *)cp100fx_sdram_cold_base();
    capacity = cp100fx_sdram_cold_words();
    if (!base || capacity != CP100FX_SDRAM_WORDS - CP100FX_SDRAM_NAM_RESERVED) {
        base = 0;
        capacity = 0u;
    }
    count = 0u;
    cp100fx_sdram_pool_report.peak_used_words = 0u;
    publish();
}

int cp100fx_sdram_pool_can_replace(unsigned int owner, unsigned int words)
{
    words = rounded(words);
    if (!owner || !words ||
            (count == CP100FX_SDRAM_POOL_MAX_ALLOCATIONS && owner_index(owner) == count))
        return 0;
    return find_gap(owner, words, 0).words != 0u;
}

void *cp100fx_sdram_pool_allocate(unsigned int owner, unsigned int words)
{
    gap_t gap;
    unsigned int pos, i;
    words = rounded(words);
    if (!owner || !words || count == CP100FX_SDRAM_POOL_MAX_ALLOCATIONS ||
            owner_index(owner) != count) return 0;
    gap = find_gap(0u, words, 0);
    if (!gap.words) return 0;
    for (pos = 0u; pos < count && extents[pos].start < gap.start; ++pos) {}
    for (i = count; i > pos; --i) extents[i] = extents[i - 1u];
    extents[pos].owner = owner;
    extents[pos].start = gap.start;
    extents[pos].words = words;
    ++count;
    publish();
    return base + gap.start;
}

int cp100fx_sdram_pool_release(unsigned int owner)
{
    unsigned int i;
    if (!owner) return 0;
    i = owner_index(owner);
    if (i == count) return 0;
    --count;
    for (; i < count; ++i) extents[i] = extents[i + 1u];
    publish();
    return 1;
}

#else
void cp100fx_sdram_pool_init(void)
{
    const cp100fx_sdram_pool_stats_t empty = {0u, 0u, 0u, 0u, 0u, 0u};
    cp100fx_sdram_pool_report = empty;
}
int cp100fx_sdram_pool_can_replace(unsigned int owner, unsigned int words)
{ (void)owner; (void)words; return 0; }
void *cp100fx_sdram_pool_allocate(unsigned int owner, unsigned int words)
{ (void)owner; (void)words; return 0; }
int cp100fx_sdram_pool_release(unsigned int owner) { (void)owner; return 0; }
#endif

void cp100fx_sdram_pool_stats(cp100fx_sdram_pool_stats_t *out)
{
    if (out) *out = cp100fx_sdram_pool_report;
}
