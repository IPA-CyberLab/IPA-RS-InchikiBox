#include "../gdiscale/api.h"
void start(void) {
    setup(6, -2, 12, 4);
    note(SetStretchBltMode(D, 4));
    for (int i = 0; i < 6; i++) {
        CHECK(SetBrushOrgEx(D, i, -i, 0), 20);
        OBS(SCALE(0, 0, 6, 2, i, 1, 7, 3));
        dump(&dst);
    }
    finish();
}
