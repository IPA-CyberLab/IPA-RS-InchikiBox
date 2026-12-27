#include "../gdiscale/api.h"
void start(void) {
    setup(2, -2, 2, 2);
    OBS(GetStretchBltMode(0));
    OBS(SetStretchBltMode(0, 3));
    OBS(GetStretchBltMode(D));
    int modes[] = {3, 4, 2, 1, 0, 5, -1, 0x10003, 0x40000001, 4, 3};
    for (U i = 0; i < sizeof modes / sizeof *modes; i++) {
        OBS(SetStretchBltMode(D, modes[i]));
        OBS(GetStretchBltMode(D));
        note(GetStretchBltMode(S));
    }
    finish();
}
