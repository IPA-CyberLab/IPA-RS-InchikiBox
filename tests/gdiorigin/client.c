#include "../gdiscale/api.h"
static void readback(H h) {
    Point pt = {111, 222};
    OBS(GetBrushOrgEx(h, &pt));
    note(pt.x);
    note(pt.y);
}
void start(void) {
    setup(2, 2, 2, -2);
    readback(D);
    readback(0);
    OBS(SetBrushOrgEx(D, 23, -45, 0));
    readback(D);
    readback(S);
    OBS(SetStretchBltMode(D, 4));
    readback(D);
    int values[] = {0, -1, 32767, -32768, 65535, 100001, 0x12345678};
    for (U i = 0; i < 7; i++) {
        Point pt = {88, 99};
        OBS(SetBrushOrgEx(D, values[i], -values[i], &pt));
        note(pt.x);
        note(pt.y);
        readback(D);
    }
    finish();
}
