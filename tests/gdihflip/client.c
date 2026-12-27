#include "../gdiscale/api.h"
void start(void) {
    setup(5, 3, 8, -5);
    note(SetStretchBltMode(D, 4));
    for (int i = 0; i < 4; i++) {
        clear(&dst, 0xfe0000);
        OBS(SCALE(i & 1 ? 4 : 0, 0, i & 1 ? -5 : 5, 3, 0, i & 2 ? 4 : 0, 8, i & 2 ? -5 : 5));
        dump(&dst);
    }
    finish();
}
