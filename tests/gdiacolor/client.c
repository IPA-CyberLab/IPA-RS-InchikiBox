#include "../gdiscale/api.h"
void start(void) {
    setup(8, -1, 8, -1);
    for (int i = 0; i < 8; i++)
        put(&src, i, 0, 0x11111111u * (2 * i + 1));
    U opacity[] = {1, 52, 64, 96, 144, 181, 245, 254, 255};
    for (int i = 0; i < 9; i++) {
        numbered(&dst);
        Blend k = {0, 0, opacity[i], 1};
        OBS(GdiAlphaBlend(D, 0, 0, 8, 1, S, 0, 0, 8, 1, k));
        dump(&dst);
    }
    finish();
}
