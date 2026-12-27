#include "../gdiscale/api.h"
void start(void) {
    setup(5, -3, 8, 6);
    for (int k = 1; k <= 3; k++) {
        OBS(SetStretchBltMode(D, k));
        OBS(SCALE(0, 0, 5, 3, 0, 0, 8, 6));
        dump(&dst);
        OBS(SCALE(1, 0, 3, 2, 0, 0, 7, 5));
        flush();
        for (U y = 0; y < 2; y++)
            for (U x = 1; x < 4; x++)
                note(get(&dst, x, y));
    }
    finish();
}
