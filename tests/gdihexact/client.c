#include "../gdiscale/api.h"
void start(void) {
    setup(6, -3, 6, 3);
    note(SetStretchBltMode(D, 4));
    for (int i = 0; i < 4; i++) {
        clear(&dst, 0xfedcba98);
        OBS(SCALE(0, 0, 6, 3, 0, 0, 6 - (i & 1), 3 - (i >> 1)));
        dump(&dst);
    }
    finish();
}
