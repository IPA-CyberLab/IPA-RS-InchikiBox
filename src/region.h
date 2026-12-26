// One bit per pixel in a client area. Each broker slot owns a pending
// region and a separate immutable clip for its current paint operation.
_Static_assert(Width <= 255 && Height <= 255 && Width % 32 == 0, "packed client geometry");
typedef struct {
    u32 rows[Height][Width / 32];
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
                r->rows[y][i] |= mask;
            else
                r->rows[y][i] &= ~mask;
        }
}
static int in_region(const Region *r, unsigned x, unsigned y) {
    return x < Width && y < Height && ((r->rows[y][x / 32] >> (x % 32)) & 1);
}
// Low DWORD is a bounding box in client pixels, high DWORD is the GDI
// region type. Count covered pixels to distinguish holes from a rectangle.
static u64 describe_region(const Region *r) {
    unsigned left = Width, top = Height, right = 0, bottom = 0, count = 0;
    for (unsigned y = 0; y < Height; y++)
        for (unsigned i = 0; i < Width / 32; i++) {
            u32 bits = r->rows[y][i];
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
        return 1ul << 32;
    u64 type = count == (right - left) * (bottom - top) ? 2 : 3;
    return (type << 32) | left | (top << 8) | (right << 16) | (bottom << 24);
}
