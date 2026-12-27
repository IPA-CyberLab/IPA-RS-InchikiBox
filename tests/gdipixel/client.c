#include "../gdiscale/api.h"
void start(void) {
    setup(5, -1, 5, -1);
    U input[] = {0, 0xffffffff, 0x80604020, 0x01010101, 0xfefd2809};
    for (U i = 0; i < 5; i++)
        put(&src, i, 0, input[i]);
    U opacity[] = {0, 1, 2, 31, 63, 64, 127, 128, 129, 192, 253, 254, 255};
    for (U i = 0; i < 13; i++) {
        clear(&dst, 0x805523ea);
        Blend k = {0, 0, opacity[i], 1};
        OBS(GdiAlphaBlend(D, 0, 0, 5, 1, S, 0, 0, 5, 1, k));
        dump(&dst);
    }
    finish();
}
