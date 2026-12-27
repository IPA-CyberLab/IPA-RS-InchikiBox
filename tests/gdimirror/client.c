#include "../gdiscale/api.h"
void start(void) {
    setup(5, -2, 4, 2);
    note(SetStretchBltMode(D, 3));
    for (U i = 0; i < 7; i++) {
        clear(&dst, 0);
        int dx = i & 1, sx = i & 2, dy = i & 4;
        OBS(SCALE(dx ? 4 : 0, dy ? 1 : 0, dx ? -5 : 5, dy ? -2 : 2, sx ? 3 : 0, 0, sx ? -4 : 4, 2));
        dump(&dst);
    }
    finish();
}
