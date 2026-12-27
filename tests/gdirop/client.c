#include "../gdiscale/api.h"
void start(void) {
    setup(3, 2, 2, -2);
    note(SetStretchBltMode(D, 3));
    U ops[] = {Copy,     Xor,     0x8800c6, 0xee0086, 0x330008,
               0xc000ca, Pattern, Invert,   0x000042, 0xff0062};
    for (U i = 0; i < 10; i++) {
        clear(&dst, 0x43567981);
        OBS(StretchBlt(D, 0, 0, 3, 2, S, 0, 0, 2, 2, ops[i]));
        dump(&dst);
    }
    finish();
}
