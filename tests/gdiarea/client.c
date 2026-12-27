#include "../gdiscale/api.h"
void start(void) {
    setup(5, -3, 3, 2);
    Blend k = {0, 0, 168, 0};
    note(SetStretchBltMode(D, 1));
    for (int j = 0; j < 5; j++) {
        clear(&dst, 0xd1423234);
        OBS(GdiAlphaBlend(D, j == 1 ? -2 : 0, j == 2 ? 1 : 0, j == 3 ? 2 : 5, j == 4 ? 1 : 3, S, 0,
                          0, 3, 2, k));
        dump(&dst);
        note(GetStretchBltMode(D));
    }
    finish();
}
