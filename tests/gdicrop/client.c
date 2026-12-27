#include "../gdiscale/api.h"
void start(void) {
    setup(4, -3, 6, 3);
    note(SetStretchBltMode(D, 3));
    for (int i = -3; i < 3; i++) {
        clear(&dst, 0x12345678);
        OBS(SCALE(i, i % 2, 6, 4, 0, 0, 5, 3));
        dump(&dst);
    }
    finish();
}
