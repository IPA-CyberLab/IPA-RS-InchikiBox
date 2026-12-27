#include "../gdiscale/api.h"
void start(void) {
    init(&dst, 4, 2, 32);
    init(&src, 3, -2, 24);
    numbered(&src);
    U opacity[] = {0, 1, 128, 255};
    for (U i = 0; i < 4; i++) {
        clear(&dst, 0x88a71f45);
        Blend k = {0, 0, opacity[i], 0};
        OBS(AlphaBlend(D, 0, 0, 4, 2, S, 0, 0, 3, 2, k));
        dump(&dst);
    }
    Blend k = {0, 0, 128, 1};
    OBS(AlphaBlend(D, 0, 0, 4, 2, S, 0, 0, 3, 2, k));
    dump(&dst);
    k.format = 0;
    OBS(AlphaBlend(S, 0, 0, 3, 2, D, 0, 0, 4, 2, k));
    dump(&src);
    finish();
}
