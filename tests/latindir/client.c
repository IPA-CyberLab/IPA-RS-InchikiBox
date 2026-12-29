// Cross-check Latin-1 and the extra printable characters of Windows-1252.
// Compare both public functions on an explicit-length string with NULs.
#include "../msipkg/output.h"
API int GetStringTypeW(D, const W *, int, W *);
API int GetStringTypeExW(D, D, const W *, int, W *);
static const W extra[] = {
    0x20ac, 0x201a, 0x0192, 0x201e, 0x2026, 0x2020, 0x2021, 0x02c6, 0x2030,
    0x0160, 0x2039, 0x0152, 0x017d, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022,
    0x2013, 0x2014, 0x02dc, 0x2122, 0x0161, 0x203a, 0x0153, 0x017e, 0x0178};
enum { Total = 256 + sizeof extra / sizeof extra[0] };
static W sample[Total], first[Total + 1], second[Total + 1];
static void bits(W value, D digits) {
    static const char hex[] = "0123456789abcdef";
    CHECK(pos + digits <= sizeof(out), 6);
    while (digits) {
        --digits;
        out[pos++] = hex[value >> (4 * digits) & 15];
    }
}
static void classify(D kind) {
    first[Total] = second[Total] = 0xabcd;
    CHECK(GetStringTypeW(kind, sample, Total, first), 10 + kind);
    CHECK(GetStringTypeExW(0x411, kind, sample, Total, second), 20 + kind);
    CHECK(first[Total] == 0xabcd && second[Total] == 0xabcd, 30 + kind);
    D total = 0;
    for (D i = 0; i < Total; ++i) {
        CHECK(first[i] == second[i], 40 + kind);
        total += (i + 1) * first[i];
    }
    append(kind == 2 ? "dir=" : " flags=");
    number(total);
    append("/");
    for (D i = 160; i < Total; ++i) {
        CHECK(kind != 2 || first[i] < 16, 5);
        bits(first[i], kind == 2 ? 1 : 4);
    }
}
void start(void) {
    for (D i = 0; i < Total; ++i)
        sample[i] = i < 256 ? i : extra[i - 256];
    classify(2);
    D written = 0;
    CHECK(WriteFile(GetStdHandle(-11), out, pos, &written, 0) && written == pos, 7);
    pos = 0;
    classify(4);
    finish(0);
}
