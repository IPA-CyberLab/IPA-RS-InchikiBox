#include "../gdiscale/api.h"
// Isolate the contribution of two dots at different offsets. Keep all
// surrounding source pixels constant between transfers.
static inline void pair(int horizontal, U first, U second, U background) {
    setup(5, -3, 7, 4);
    CHECK(SetStretchBltMode(D, 4) && SetBrushOrgEx(D, 0, 0, 0), 20);
    for (U i = 0; i < (horizontal ? 6u : 4u); i++) {
        clear(&src, background);
        put(&src, 1, 0, first);
        put(&src, horizontal ? i : 2, horizontal ? 1 : i, second);
        CHECK(SCALE(0, 0, 5, 3, 0, 0, 7, 4), 21);
        dump(&dst);
    }
    finish();
}
static inline void outside(int sx, int sy, int stepX, int stepY, U foreground) {
    setup(5, -3, 7, 4);
    CHECK(SetStretchBltMode(D, 4) && SetBrushOrgEx(D, 0, 0, 0), 20);
    clear(&src, foreground);
    for (int i = 0; i < 5; i++) {
        clear(&dst, 0x1010ff);
        OBS(SCALE(0, 0, 5, 3, sx + stepX * i, sy + stepY * i, 7, 4));
        dump(&dst);
    }
    finish();
}
