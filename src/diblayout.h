#pragma once
// A bitmap can be selected by a DC without being an addressable DIB.
// Keep all allocations in a worker's private, non-executable mapping.
enum { BitmapCount = 16, PixelBytes = 2 << 20 };
#define DIB_BASE (STACK + 0x10000000ul)
#define DIB_ADDRESS(i) (DIB_BASE + (u64)(i) * PixelBytes)
#define DIB_RANGE (BitmapCount * PixelBytes)
typedef struct {
    u64 id;
    u32 offset, committed;
    u32 width, height, row, bits;
    unsigned dib, top_down;
} Surface;
static u8 *pixel_pool;
static unsigned pixel_capacity = PixelBytes;
static Surface bitmaps[BitmapCount];
static u64 dib_address(const Surface *b) {
    return b->dib ? DIB_ADDRESS(b - bitmaps) : 0;
}
static u8 *dib_range(u64 address, u64 length, int rights) {
    u64 delta = address - DIB_BASE;
    if (delta >= DIB_RANGE || (rights & X))
        return 0;
    const Surface *b = bitmaps + delta / PixelBytes;
    unsigned start = delta % PixelBytes;
    if (!b->id || !b->dib || start >= b->committed || length > b->committed - start)
        return 0;
    return pixel_pool + b->offset + start;
}
