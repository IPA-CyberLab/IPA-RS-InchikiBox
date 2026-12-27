#include "../gdiscale/api.h"
void start(void) {
    init(&dst, 6, -2, 32);
    note(SetStretchBltMode(D, 3));
    for (int i = 0; i < 6; i++) {
        numbered(&dst);
        OBS(StretchBlt(D, i % 3, 0, 4, 2, D, i % 2, 0, i + 1, 1, Copy));
        dump(&dst);
    }
    finish();
}
