#include "../gdiscale/api.h"
void start(void) {
    init(&dst, 5, -2, 32);
    init(&src, 3, 2, 24);
    numbered(&src);
    for (int w = 2; w <= 5; w++) {
        clear(&dst, 0x55000044);
        OBS(TransparentBlt(D, 0, 0, w, 2, S, 0, 0, 3, 2, 0x40404));
        dump(&dst);
    }
    clear(&src, 0x102030);
    OBS(GdiTransparentBlt(S, 0, 0, 3, 2, D, 0, 0, 5, 2, 0x030303));
    dump(&src);
    finish();
}
