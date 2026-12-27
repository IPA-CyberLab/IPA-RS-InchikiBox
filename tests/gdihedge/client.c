#include "../gdiscale/api.h"
void start(void) {
    setup(5, -2, 7, 3);
    note(SetStretchBltMode(D, 4));
    for (int i = -3; i <= 3; i++) {
        clear(&dst, 0xface2345);
        OBS(SCALE(0, 0, 5, 2, i, 0, 7, 3));
        dump(&dst);
    }
    finish();
}
