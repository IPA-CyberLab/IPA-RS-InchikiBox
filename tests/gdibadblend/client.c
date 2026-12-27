#include "../gdiscale/api.h"
void start(void) {
    setup(4, -1, 4, -1);
    for (int j = 0; j < 15; j++) {
        clear(&dst, 0x75142332);
        Blend k = {j == 0, j == 1, 128, j == 2 ? 2 : 0};
        OBS(AlphaBlend(j == 3 ? 0 : D, j == 4 ? 9 : 0, 0,
                       j == 5   ? 0
                       : j == 6 ? -2
                                : 2,
                       1,
                       j == 7    ? 0
                       : j >= 12 ? D
                                 : S,
                       j == 8    ? -1
                       : j == 9  ? 3
                       : j == 13 ? 1
                       : j == 14 ? 2
                                 : 0,
                       0,
                       j == 10   ? 0
                       : j == 11 ? -2
                                 : 2,
                       1, k));
        dump(&dst);
    }
    finish();
}
