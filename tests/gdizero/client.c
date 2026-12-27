#include "../gdiscale/api.h"
void start(void) {
    setup(3, -2, 3, -2);
    note(SetStretchBltMode(D, 3));
    OBS(StretchBlt(0, 0, 0, 2, 2, S, 0, 0, 3, 2, Copy));
    OBS(StretchBlt(D, 0, 0, 2, 2, 0, 0, 0, 3, 2, Copy));
    for (int k = 0; k < 10; k++) {
        clear(&dst, 0);
        OBS(SCALE(k == 4 ? 8 : 0, 0, k == 0 ? 0 : 3, k == 1 ? 0 : 2,
                  k == 5   ? -1
                  : k == 6 ? 1
                  : k == 7 ? 3
                           : 0,
                  k == 8 ? -1 : 0, k == 2 ? 0 : 3,
                  k == 3   ? 0
                  : k == 9 ? 3
                           : 2));
        dump(&dst);
    }
    finish();
}
