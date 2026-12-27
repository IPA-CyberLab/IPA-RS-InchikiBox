#include "../gdiscale/api.h"
void start(void) {
    setup(5, 3, 3, -2);
    put(&src, 1, 0, 0xab112233);
    put(&src, 0, 1, 0x00112233);
    OBS(TransparentBlt(D, 0, 0, 5, 3, S, 0, 0, 3, 2, 0x332211));
    dump(&dst);
    clear(&dst, 0x22112233);
    OBS(GdiTransparentBlt(D, 0, 0, 5, 3, S, 0, 0, 3, 2, 0x332211));
    dump(&dst);
    clear(&dst, 0x67778899);
    OBS(TransparentBlt(D, 0, 0, 3, 2, S, 0, 0, 3, 2, 0x332211));
    dump(&dst);
    clear(&dst, 0x778899aa);
    OBS(GdiTransparentBlt(D, 0, 0, 3, 2, S, 0, 0, 3, 2, 0x332211));
    dump(&dst);
    finish();
}
