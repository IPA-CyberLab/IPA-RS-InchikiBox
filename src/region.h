// One bit per pixel in a client area. Each broker slot owns a pending
// region and a separate immutable clip for its current paint operation.
#include "geometry.h"
_Static_assert(MaxWidth < 4096 && MaxHeight < 4096 && MaxWidth % 32 == 0 && SmallWidth % 32 == 0,
               "packed client geometry");
#define RegionMask ((1ul << 48) - 1)
static unsigned region_bytes(void) {
    return Width * Height / 8;
}
typedef struct {
    u32 rows[MaxWidth * MaxHeight / 32];
} Region;
static void change_region(Region *r, int left, int top, int right, int bottom, int add) {
    if (left < 0)
        left = 0;
    if (top < 0)
        top = 0;
    if (right > Width)
        right = Width;
    if (bottom > Height)
        bottom = Height;
    if (left >= right || top >= bottom)
        return;
    unsigned first = (unsigned)left / 32, last = ((unsigned)right - 1) / 32;
    for (int y = top; y < bottom; y++)
        for (unsigned i = first; i <= last; i++) {
            u32 mask = ~0u;
            if (i == first)
                mask &= ~0u << (left % 32);
            if (i == last)
                mask &= ~0u >> (31 - ((right - 1) % 32));
            if (add)
                r->rows[y * (Width / 32) + i] |= mask;
            else
                r->rows[y * (Width / 32) + i] &= ~mask;
        }
}
static int in_region(const Region *r, unsigned x, unsigned y) {
    return x < Width && y < Height && ((r->rows[y * (Width / 32) + x / 32] >> (x % 32)) & 1);
}
// Four 12-bit coordinates in client pixels, high 16 bits are the GDI
// region type. Count covered pixels to distinguish holes from a rectangle.
static u64 describe_region(const Region *r) {
    unsigned left = Width, top = Height, right = 0, bottom = 0, count = 0;
    for (unsigned y = 0; y < Height; y++)
        for (unsigned i = 0; i < Width / 32; i++) {
            u32 bits = r->rows[y * (Width / 32) + i];
            if (!bits)
                continue;
            unsigned lo = i * 32 + __builtin_ctz(bits), hi = i * 32 + 32 - __builtin_clz(bits);
            if (lo < left)
                left = lo;
            if (hi > right)
                right = hi;
            if (y < top)
                top = y;
            bottom = y + 1;
            while (bits) {
                bits &= bits - 1;
                count++;
            }
        }
    if (!count)
        return 1ul << 48;
    u64 type = count == (right - left) * (bottom - top) ? 2 : 3;
    return (type << 48) | left | (top << 12) | ((u64)right << 24) | ((u64)bottom << 36);
}
