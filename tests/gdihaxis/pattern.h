// Unit impulses on a uniform background. Inspect one axis at a time,
// keeping all orthogonal rows constant.
#include "../gdiscale/api.h"
static void response(U from, U to, U height, U rows, U low, U high) {
    setup(to, -(int)rows, from, height);
    note(SetStretchBltMode(D, 4));
    note(SetBrushOrgEx(D, 0, 0, 0));
    for (U i = 0; i < from; i++) {
        clear(&src, low);
        for (U y = 0; y < height; y++)
            put(&src, i, y, high);
        CHECK(SCALE(0, 0, to, rows, 0, 0, from, height), 20);
        flush();
        for (U x = 0; x < to; x++)
            note(get(&dst, x, rows / 2));
    }
    finish();
}
