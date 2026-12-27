#include "../gdiscale/api.h"
void start(void) {
    init(&dst, 4, -3, 32);
    Vertex v[] = {
        {-3, -1, 0x8800, 0x0040, 0xdd00, 0}, {5, 5, 0xed00, 0x8800, 0xff00, 0}, {3, 1, 0, 0, 0, 0}};
    U index[] = {0, 1, 1, 2};
    for (U i = 0; i < 6; i++) {
        clear(&dst, 0xff123456);
        OBS(GradientFill(D, v, 3, index, 1 + (i / 2) % 2, i % 2));
        dump(&dst);
        if (i == 3)
            v[0].x = v[1].x;
    }
    finish();
}
