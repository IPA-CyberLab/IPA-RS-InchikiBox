// Only an unpublished synthetic product code. Do not enumerate anything.
#include "api.h"
static void pair(D status, D same) {
    if (pos)
        append(",");
    number(status);
    append(",");
    number(same);
}
void start(void) {
    D value[2] = {0xaabbccdd, 0x11223344};
    char id[39];
    narrow(id, unseen);
    D r = MsiIsProductElevatedW(unseen, value);
    pair(r, value[0] == 0xaabbccdd);
    value[0] = 0xaabbccdd;
    r = MsiIsProductElevatedA(id, value);
    pair(r, value[0] == 0xaabbccdd);
    D n = 8;
    W outW[8] = {0x5555};
    char outA[8] = {'!'};
    r = MsiGetProductInfoW(unseen, L"AssignmentType", outW, &n);
    pair(r, n == 8 && outW[0] == 0x5555);
    n = 8;
    r = MsiGetProductInfoA(id, "AssignmentType", outA, &n);
    pair(r, n == 8 && outA[0] == '!');
    CHECK(value[1] == 0x11223344, 1);
    finish(0);
}
