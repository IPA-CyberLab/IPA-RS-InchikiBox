#include "../gdiscale/api.h"
void start(void) {
    setup(4, 2, 7, 2);
    note(SetStretchBltMode(D, 1));
    for (int i = 0; i < 8; i++) {
        clear(&dst, 0x54321987);
        OBS(TransparentBlt(D, i == 0 ? -1 : 0, 0,
                           i == 2   ? 0
                           : i == 3 ? -4
                                    : 4,
                           2, S, i == 4 ? 1 : 0, 0,
                           i == 5   ? 0
                           : i == 6 ? -7
                                    : 7,
                           2, i == 7 ? 0xff020202 : 0x020202));
        dump(&dst);
        note(GetStretchBltMode(D));
    }
    finish();
}
