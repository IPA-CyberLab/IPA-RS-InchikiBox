#include "../gdiscale/api.h"
void start(void) {
    setup(7, 2, 7, -2);
    for (U i = 0; i < 14; i++) {
        U a = (19 * i + 1) & 255;
        put(&src, i % 7, i / 7, (a << 24) | ((a / 2) << 16) | ((a / 3) << 8) | a);
    }
    U opacity[] = {35, 117, 181, 255};
    for (U i = 0; i < 4; i++) {
        clear(&dst, 0xbba47394);
        Blend k = {0, 0, opacity[i], 1};
        OBS(AlphaBlend(D, 0, 0, 7, 2, S, 0, 0, 7, 2, k));
        dump(&dst);
    }
    finish();
}
