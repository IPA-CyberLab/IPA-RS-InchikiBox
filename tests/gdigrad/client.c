#include "../gdiscale/api.h"
void start(void) {
    init(&dst, 7, -3, 32);
    Vertex v[] = {{0, 0, 0x102, 0x54fa, 0xefed, 0}, {7, 3, 0xfad0, 0xef00, 0x0100, 0xff00}};
    U index[] = {0, 1};
    for (U i = 0; i < 4; i++) {
        clear(&dst, 0xabcdef01);
        index[0] = i / 2;
        index[1] = 1 - i / 2;
        if (i < 2) {
            OBS(GradientFill(D, v, 2, index, 1, i % 2));
        } else {
            OBS(GdiGradientFill(D, v, 2, index, 1, i % 2));
        }
        dump(&dst);
    }
    finish();
}
