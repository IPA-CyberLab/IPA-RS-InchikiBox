#include "../gdiscale/api.h"
void start(void) {
    init(&dst, 5, -3, 24);
    init(&src, 7, 4, 24);
    note(SetStretchBltMode(D, 4));
    clear(&src, 0x006691b4);
    for (int i = 0; i < 5; i++) {
        put(&src, i + 1, i % 4, 0x00f28930);
        OBS(SCALE(0, 0, 5, 3, 0, 0, 7, 4));
        dump(&dst);
    }
    finish();
}
