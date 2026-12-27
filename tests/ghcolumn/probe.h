#include "../gdiscale/api.h"
// Compare one-dimensional impulses with the same colors in a two-axis
// reduction. Red, green and blue carry three different amplitudes.
static inline void strip(int vertical, U w, U h, U d, U t, U low, U high) {
    setup(d, t, w, -(int)h);
    CHECK(SetStretchBltMode(D, 4) && SetBrushOrgEx(D, 0, 0, 0), 20);
    for (U i = 0; i < (vertical ? h : w); i++) {
        clear(&src, low);
        for (U j = 0; j < (vertical ? w : h); j++)
            put(&src, vertical ? j : i, vertical ? i : j, high);
        CHECK(SCALE(0, 0, d, t, 0, 0, w, h), 21);
        flush();
        for (U k = 0; k < (vertical ? t : d); k++)
            note(get(&dst, vertical ? d / 2 : k, vertical ? k : t / 2));
    }
    finish();
}
static inline void dots(U bits, U spot, U value, U paper) {
    init(&dst, 5, -3, bits);
    init(&src, 7, 4, bits);
    CHECK(SetStretchBltMode(D, 4) && SetBrushOrgEx(D, 0, 0, 0), 20);
    for (U i = 0; i < 6; i++) {
        clear(&src, paper);
        for (U j = spot ? i : 0; j <= i; j++)
            put(&src, 1 + j % 5, j % 4, value);
        clear(&dst, 0xfacade);
        CHECK(SCALE(0, 0, 5, 3, 0, 0, 7, 4), 21);
        dump(&dst);
        for (U y = 0; y < 4; y++)
            for (U x = 0; x < 7; x++) {
                int selected = 0;
                for (U j = spot ? i : 0; j <= i; j++)
                    if (x == 1 + j % 5 && y == j % 4)
                        selected = 1;
                CHECK(get(&src, x, y) == (selected ? value : paper), 22);
            }
    }
    finish();
}
