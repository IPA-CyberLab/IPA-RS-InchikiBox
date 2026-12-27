#include "../gdiscale/api.h"
void start(void) {
    init(&dst, 6, 4, 32);
    Vertex v[] = {{0, 0, 0xff00, 0, 0, 0},
                  {6, 0, 0, 0xff00, 0, 0},
                  {0, 4, 0, 0, 0xff00, 0},
                  {6, 4, 0xff00, 0xff00, 0xff00, 0}};
    U index[] = {0, 1, 2, 2, 1, 3};
    clear(&dst, 0x88776655);
    OBS(GradientFill(D, v, 4, index, 1, 2));
    dump(&dst);
    OBS(GdiGradientFill(D, v, 4, index + 3, 1, 2));
    dump(&dst);
    clear(&dst, 0x88776655);
    v[0].x = 2;
    v[1].y = 1;
    OBS(GradientFill(D, v, 4, index, 1, 2));
    dump(&dst);
    finish();
}
