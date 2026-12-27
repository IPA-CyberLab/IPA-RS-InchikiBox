#include "../gdiscale/api.h"
void start(void) {
    setup(7, -1, 14, 4);
    note(SetStretchBltMode(D, 4));
    for (int i = 1; i <= 10; i++) {
        clear(&src, 0);
        for (int x = 0; x < i; x++)
            for (int y = 0; y < 4; y++)
                put(&src, x, y, 0xff010101);
        OBS(SCALE(0, 0, 7, 1, 0, 0, 14, 4));
        dump(&dst);
    }
    finish();
}
