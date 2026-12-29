// Explicit Windows-932 single-byte conversions and the two end points
// of its private double-byte region. No dependency on the host ACP.
#include "../msipkg/output.h"
API int MultiByteToWideChar(D, D, const char *, int, W *, int);
API D GetLastError(void);
API int GetStringTypeW(D, const W *, int, W *);
API int GetStringTypeExW(D, D, const W *, int, W *);
static W single[256], a[257], b[257];
static void classify(D type) {
    a[256] = b[256] = 0xcafe;
    CHECK(GetStringTypeW(type, single, 256, a), 10 + type);
    CHECK(GetStringTypeExW(0x411, type, single, 256, b), 20 + type);
    CHECK(a[256] == 0xcafe && b[256] == 0xcafe, 30 + type);
    D sum = 0;
    for (D i = 0; i < 256; ++i) {
        CHECK(a[i] == b[i], 40 + type);
        sum += a[i] * (i + 1);
    }
    append(" c");
    number(type);
    append("=");
    number(sum);
    static const D indices[] = {0, 32, 128, 160, 161, 165, 166, 176, 221, 222, 223, 253, 254, 255};
    for (D i = 0; i < sizeof indices / sizeof indices[0]; ++i) {
        append(",");
        number(a[indices[i]]);
    }
    static const W private_pair[] = {0xe000, 0xe757};
    CHECK(GetStringTypeW(type, private_pair, 2, a), 50 + type);
    append(",");
    number(a[0]);
    append(",");
    number(a[1]);
}
void start(void) {
    D converted = 0;
    for (D i = 0; i < 256; ++i) {
        if ((i >= 0x81 && i <= 0x9f) || (i >= 0xe0 && i <= 0xfc)) {
            single[i] = ' ';
            continue;
        }
        char byte = (char)i;
        W strict = 0;
        int n = MultiByteToWideChar(932, 8, &byte, 1, &strict, 1);
        if (i == 0xa0 || i >= 0xfd)
            CHECK(!n && GetLastError() == 1113, 3);
        else
            CHECK(n == 1, 4);
        CHECK(MultiByteToWideChar(932, 0, &byte, 1, single + i, 1) == 1, 1);
        CHECK(strict == single[i], 5);
        converted++;
    }
    CHECK(single[160] == 0xf8f0 && single[253] == 0xf8f1 &&
              single[254] == 0xf8f2 && single[255] == 0xf8f3,
          2);
    append("single=");
    number(converted);
    for (D type = 1; type <= 4; type <<= 1)
        classify(type);
    finish(0);
}
