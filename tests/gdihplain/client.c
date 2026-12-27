#include "../gdiscale/api.h"
void start(void) {
    setup(5, 1, 14, 6);
    note(SetStretchBltMode(D, 4));
    U c[] = {0,          0xff000000, 0x00010101, 0x45454545, 0xff7f80ff,
             0x0000ff00, 0x00ff0000, 0x000000ff, 0xffffffff};
    for (U i = 0; i < sizeof(c) / sizeof(*c); i++) {
        clear(&src, c[i]);
        OBS(SCALE(0, 0, 5, 1, 0, 0, 14, 6));
        dump(&dst);
    }
    finish();
}
