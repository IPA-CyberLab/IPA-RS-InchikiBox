// The broker owns the update region and an immutable clip for each DC.
// Rows use copy-on-write. Whole rectangles need just one distinct mask.
#include "geometry.h"
// Fixed panes share a frame. A floating popup may span both panes. This
// selection is made at startup, before any region is allocated or used.
static int workspace, headless, virtual_width, virtual_height;
static int work_width, work_height;
#define WorkWidth (work_width ? work_width : ScreenWidth)
#define WorkHeight (work_height ? work_height : ScreenHeight)
enum { MaxSurfaceWidth = Tiles * MaxWidth, MaxMonitorWidth = 1920, MaxMonitorHeight = 1080 };
#define SeparatePlanes (workspace || headless)
#define ScreenWidth (virtual_width ? virtual_width : Tiles * Width)
#define ScreenHeight (virtual_height ? virtual_height : Height)
#define SurfaceWidth (SeparatePlanes ? ScreenWidth : Width)
#define RowWords ((SurfaceWidth + 31) / 32)
_Static_assert(MaxMonitorWidth < 4096 && MaxMonitorHeight < 4096 && MaxSurfaceWidth % 32 == 0 &&
                   SmallWidth % 32 == 0,
               "packed client geometry");
#define RegionMask ((1ul << 48) - 1)
enum { RegionRows = 4096, RegionWords = MaxMonitorWidth / 32 };
typedef struct {
    u32 bits[RegionWords], users;
    u16 free_next, left, right, count;
} RegionRow;
typedef struct {
    RegionRow row[RegionRows + 1]; // zero always represents an empty row
    unsigned free_head, allocated;
} RegionPool;
typedef struct {
    u16 row[MaxMonitorHeight];
} Region;
static RegionPool *region_pool(void);
static void put_row(u16 *index, u16 next) {
    if (*index == next)
        return;
    RegionPool *pool = region_pool();
    if (next)
        pool->row[next].users++;
    if (*index) {
        RegionRow *prior = &pool->row[*index];
        if (!prior->users)
            fail("region reference", *index);
        if (!--prior->users) {
            prior->free_next = pool->free_head;
            pool->free_head = *index;
        }
    }
    *index = next;
}
static void replace_region(Region *dest, const Region *source) {
    for (int y = 0; y < ScreenHeight; y++)
        put_row(dest->row + y, source ? source->row[y] : 0);
}
static u16 keep_row(const u32 *bits) {
    unsigned left = SurfaceWidth, right = 0, count = 0;
    for (int i = 0; i < RowWords; i++) {
        u32 word = bits[i];
        if (!word)
            continue;
        if (!count)
            left = i * 32 + __builtin_ctz(word);
        right = (i + 1) * 32 - __builtin_clz(word);
        count += __builtin_popcount(word);
    }
    if (!count)
        return 0;
    RegionPool *pool = region_pool();
    unsigned id = pool->free_head;
    if (id)
        pool->free_head = pool->row[id].free_next;
    else if (pool->allocated < RegionRows)
        id = ++pool->allocated;
    else
        fail("complex display region exceeds row budget", RegionRows);
    RegionRow *r = pool->row + id;
    r->left = left;
    r->right = right;
    r->count = count;
    memcpy(r->bits, bits, RowWords * sizeof(u32));
    return id;
}
static void change_region(Region *r, int left, int top, int right, int bottom, int add) {
    if (left < 0)
        left = 0;
    if (top < 0)
        top = 0;
    if (right > SurfaceWidth)
        right = SurfaceWidth;
    if (bottom > ScreenHeight)
        bottom = ScreenHeight;
    if (left >= right || top >= bottom)
        return;
    unsigned first = (unsigned)left / 32, last = ((unsigned)right - 1) / 32;
    unsigned prior = ~0u;
    u16 changed = 0;
    for (int y = top; y < bottom; y++) {
        unsigned id = r->row[y];
        if (id != prior) {
            const u32 *src = region_pool()->row[id].bits;
            u32 bits[RegionWords];
            int different = 0;
            memcpy(bits, src, RowWords * sizeof(u32));
            for (unsigned i = first; i <= last; i++) {
                u32 mask = ~0u;
                if (i == first)
                    mask &= ~0u << (left % 32);
                if (i == last)
                    mask &= ~0u >> (31 - ((right - 1) % 32));
                bits[i] = add ? src[i] | mask : src[i] & ~mask;
                different |= bits[i] != src[i];
            }
            prior = id;
            changed = different ? keep_row(bits) : id;
        }
        put_row(r->row + y, changed);
    }
}
static int in_region(const Region *r, unsigned x, unsigned y) {
    if (x >= (unsigned)SurfaceWidth || y >= (unsigned)ScreenHeight)
        return 0;
    return (region_pool()->row[r->row[y]].bits[x / 32] >> (x % 32)) & 1;
}
// Four 12-bit coordinates in client pixels, high 16 bits are the GDI
// region type. Count covered pixels to distinguish holes from a rectangle.
static u64 describe_region(const Region *r) {
    unsigned left = SurfaceWidth, top = ScreenHeight, right = 0, bottom = 0, count = 0;
    for (int y = 0; y < ScreenHeight; y++) {
        if (!r->row[y])
            continue;
        const RegionRow *line = region_pool()->row + r->row[y];
        if (line->left < left)
            left = line->left;
        if (line->right > right)
            right = line->right;
        if (!count)
            top = y;
        bottom = y + 1;
        count += line->count;
    }
    if (!count)
        return 1ul << 48;
    u64 type = count == (right - left) * (bottom - top) ? 2 : 3;
    return (type << 48) | left | (top << 12) | ((u64)right << 24) | ((u64)bottom << 36);
}
