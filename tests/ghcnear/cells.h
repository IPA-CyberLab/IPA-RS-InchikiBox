#include "../ghbmain/pattern.h"
// Keep one checker centred. Change exactly one adjacent pixel, one
// outside corner, or all the pixels of the surrounding rectangular ring.
static inline void around(U mode, U a, U b, U c) {
    setup(5, -4, 6, 5);
    CHECK(SetStretchBltMode(D, 4) && SetBrushOrgEx(D, 0, 0, 0), 20);
    for (int i = 0; i < 4; i++) {
        clear(&src, b);
        put(&src, 2, 1, a);
        put(&src, 3, 2, a);
        int x = 2 + (i & 1), y = 1 + (i >> 1);
        int u = x == 2 ? 1 : 4, v = y == 1 ? 0 : 3;
        if (mode == 0)
            put(&src, u, y, c);
        if (mode == 1)
            put(&src, x, v, c);
        if (mode == 2)
            put(&src, u, v, c);
        if (mode == 3) {
            put(&src, u, y, c);
            put(&src, x, v, c);
        }
        if (mode == 4) {
            for (int k = 0; k <= i; k++) {
                int col = 2 + (k & 1), row = 1 + (k >> 1);
                put(&src, col == 2 ? 1 : 4, row, c);
                put(&src, col, row == 1 ? 0 : 3, c);
            }
        }
        CHECK(SCALE(0, 0, 5, 4, 0, 0, 6, 5), 21);
        dump(&dst);
    }
    finish();
}
static inline void edge(int vertical, int positive) {
    setup(4, -4, 6, 6);
    CHECK(SetStretchBltMode(D, 4) && SetBrushOrgEx(D, 0, 0, 0), 20);
    for (int i = 1; i <= 5; i++) {
        int step = positive ? i : -i;
        CHECK(SCALE(0, 0, 4, 4, vertical ? 0 : step, vertical ? step : 0, 6, 6), 21);
        dump(&dst);
    }
    finish();
}
