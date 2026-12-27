#include "../gdiscale/api.h"
void start(void) {
    setup(5, -2, 8, 3);
    note(SetStretchBltMode(D, 4));
    note(SetBrushOrgEx(D, 0, 0, 0));
    for (U i = 0; i < 7; i++) {
        clear(&dst, 0);
        OBS(SCALE(0, 0, 5, 2, 0, 0, i + 2, 3));
        dump(&dst);
    }
    finish();
}
