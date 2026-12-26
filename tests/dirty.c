#include "../src/linux.h"
#include "../src/bytes.h"
enum { Width = 160, Height = 96 };
#include "../src/region.h"
static Region shape;
static u8 expected[Height][Width];
static void compare(int l, int t, int r, int b, int add) {
    change_region(&shape, l, t, r, b, add);
    unsigned left = Width, top = Height, right = 0, bottom = 0, count = 0;
    for (int y = 0; y < Height; y++)
        for (int x = 0; x < Width; x++) {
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
        if (box != (1ul << 32))
            quit(2);
    } else {
        if ((u8)box != left || (u8)(box >> 8) != top || (u8)(box >> 16) != right ||
            (u8)(box >> 24) != bottom)
            quit(3);
        if ((box >> 32) != (count == (right - left) * (bottom - top) ? 2 : 3))
            quit(4);
    }
}
static int coord(void) {
    static u32 value = 381207;
    value = value * 1664525u + 1013904223u;
    return (int)(value >> 24) - 48;
}
void boot(void) {
    compare(-2147483647 - 1, -2147483647 - 1, 2147483647, 2147483647, 1);
    if (in_region(&shape, Width, 0) || in_region(&shape, ~0u, Height))
        quit(5);
    for (int i = 0; i < Width; i++)
        compare(i, 0, i + 1, Height, 0);
    for (unsigned i = 0; i < 700; i++) {
        int left = coord(), top = coord(), right = coord(), bottom = coord();
        compare(left, top, right, bottom, i & 1);
    }
    compare(0, 0, Width, Height, 0);
    quit(0);
}
