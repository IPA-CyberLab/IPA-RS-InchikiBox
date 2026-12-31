#include "../winproperty/api.h"
int _fltused;
static void sample(Q p, D slot) {
    static const Byte width[] = {1, 2, 2, 4, 4, 8, 8, 4, 8};
    unsigned nbytes = width[slot - 8];
    const Q marker = 0x1122334455667788ULL;
    Q bits = marker;
    D hr = CALL(p, slot, Read)(p, &bits);
    CHECK(hr || same((const Byte *)&bits + nbytes, (const Byte *)&marker + nbytes, 8 - nbytes),
          35);
    if (pos > 384) {
        D n = 0;
        CHECK(WriteFile(GetStdHandle(-11), out, pos, &n, 0) && n == pos, 30);
        pos = 0;
        append(",");
        number(hr);
    } else
        field(hr);
    field((D)bits);
    field((D)(bits >> 32));
}
static void test(Q result, D type, D slot) {
    Q p = value(result, type, type >= 1 && type <= 9);
    if (!slot)
        for (D j = 8; j <= 16; j++)
            sample(p, j);
    else
        sample(p, slot);
    release(p);
}
#define CASE(type, T, v, to)                                                                       \
    do {                                                                                           \
        Q created = 0;                                                                             \
        CHECK(!CALL(make, type + 6, D(*)(Q, T, Q *))(make, v, &created), 10 + type);               \
        test(created, type, to);                                                                   \
    } while (0)
