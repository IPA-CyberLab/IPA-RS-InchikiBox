#include "../gdiscale/api.h"
// Compare a diagonal at the two boundaries, in the middle and at the
// four corners. Input and output have opposite row order.
static inline void diagonal(int reverse, U a, U b) {
    setup(5, -4, 6, 5);
    CHECK(SetStretchBltMode(D, 4) && SetBrushOrgEx(D, 0, 0, 0), 20);
    for (U i = 0; i < 4; i++) {
        clear(&src, b);
        U x = i == 0 ? 0 : i == 3 ? 4 : 2;
        put(&src, x + reverse, i, a);
        put(&src, x + !reverse, i + 1, a);
        CHECK(SCALE(0, 0, 5, 4, 0, 0, 6, 5), 21);
        dump(&dst);
    }
    finish();
}
static inline void checker(U side) {
    setup(5, -4, 6, 5);
    CHECK(SetStretchBltMode(D, 4) && SetBrushOrgEx(D, 0, 0, 0), 20);
    for (U i = 0; i < 4; i++) {
        clear(&src, 0x717171);
        for (U y = 0; y < 5; y++)
            for (U x = 0; x < 6; x++)
                if ((x + y) % 2 == 0 && x >= i && y >= i && (!side || x + y <= i * 2 + 2))
                    put(&src, x, y, 0xb9b9b9);
        CHECK(SCALE(0, 0, 5, 4, 0, 0, 6, 5), 21);
        dump(&dst);
    }
    finish();
}
static inline void crop(int vertical, int direction, int color) {
    setup(5, -4, 7, 6);
    CHECK(SetStretchBltMode(D, 4) && SetBrushOrgEx(D, 0, 0, 0), 20);
    for (int i = 1; i <= 4; i++) {
        if (color)
            clear(&src, 0x808080);
        int x = vertical ? 0 : i * direction, y = vertical ? i * direction : 0;
        CHECK(SCALE(0, 0, 5, 4, x, y, 7, 6), 21);
        dump(&dst);
    }
    finish();
}
