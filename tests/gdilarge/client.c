#include "../gdiscale/api.h"
void start(void) {
    setup(7, 5, 3, -2);
    OBS(SetStretchBltMode(D, 3));
    OBS(SCALE(0, 0, 7, 5, 0, 0, 3, 2));
    dump(&dst);
    clear(&dst, 0);
    OBS(SCALE(1, 1, 4, 3, 0, 0, 3, 2));
    dump(&dst);
    finish();
}
