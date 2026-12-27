#include "../src/linux.h"
#include "../src/bytes.h"
static _Noreturn void fail(const char *reason, u64 detail) {
    (void)reason;
    (void)detail;
    quit(8);
}
#include "../src/region.h"
static RegionPool pool;
static RegionPool *region_pool(void) {
    return &pool;
}
static Region shape;
static u8 expected[MaxHeight][MaxSurfaceWidth];
static void compare(int l, int t, int r, int b, int add) {
    change_region(&shape, l, t, r, b, add);
    unsigned left = SurfaceWidth, top = Height, right = 0, bottom = 0, count = 0;
    for (int y = 0; y < Height; y++)
        for (int x = 0; x < SurfaceWidth; x++) {
            if (x >= l && x < r && y >= t && y < b)
                expected[y][x] = add;
            if (in_region(&shape, x, y) != expected[y][x])
                quit(1);
            if (expected[y][x]) {
                count++;
                if ((unsigned)x < left)
                    left = x;
                if ((unsigned)x >= right)
                    right = x + 1;
                if ((unsigned)y < top)
                    top = y;
                bottom = y + 1;
            }
        }
    u64 box = describe_region(&shape);
    if (!count) {
        if (box != (1ul << 48))
            quit(2);
    } else {
        if ((box & 4095) != left || (box >> 12 & 4095) != top || (box >> 24 & 4095) != right ||
            (box >> 36 & 4095) != bottom)
            quit(3);
        if ((box >> 48) != (count == (right - left) * (bottom - top) ? 2 : 3))
            quit(4);
    }
}
static int coord(void) {
    static u32 value = 381207;
    value = value * 1664525u + 1013904223u;
    return (int)(value >> (wide_screen ? 22 : 24)) - 48;
}
static void shared_rows(void) {
    Region a = {0}, b = {0};
    change_region(&a, 0, 0, SurfaceWidth, Height, 1);
    replace_region(&b, &a);
    if (pool.allocated != 1 || pool.row[a.row[0]].users != 2u * Height)
        quit(6);
    for (unsigned i = 0; i < 10000; i++) {
        int y = i % Height;
        change_region(&a, 10, y, SurfaceWidth - 1, y + 1, 0);
        if (in_region(&a, 10, y) || !in_region(&b, 10, y) || !in_region(&a, SurfaceWidth - 1, y) ||
            (describe_region(&a) >> 48) != 3)
            quit(7);
        replace_region(&a, &b);
    }
    replace_region(&a, 0);
    replace_region(&b, 0);
    if (pool.allocated != 2 || pool.row[1].users || pool.row[2].users)
        quit(9);
}
static void exercise(void) {
    compare(-2147483647 - 1, -2147483647 - 1, 2147483647, 2147483647, 1);
    if (in_region(&shape, SurfaceWidth, 0) || in_region(&shape, ~0u, Height))
        quit(5);
    for (int i = 0; i < SurfaceWidth; i++)
        compare(i, 0, i + 1, Height, 0);
    for (unsigned i = 0; i < 700; i++) {
        int left = coord(), top = coord(), right = coord(), bottom = coord();
        compare(left, top, right, bottom, i & 1);
    }
    compare(0, 0, SurfaceWidth, Height, 0);
    compare(SurfaceWidth - 1, Height - 1, SurfaceWidth, Height, 1);
    compare(0, 0, SurfaceWidth, Height, 0);
}
void boot(void) {
    shared_rows();
    exercise();
    wide_screen = 1;
    exercise();
    workspace = 1;
    exercise();
    quit(0);
}
