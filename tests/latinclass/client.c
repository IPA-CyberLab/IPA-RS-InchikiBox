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
static void bits(W value) {
    static const char hex[] = "0123456789abcdef";
    CHECK(pos + 3 <= sizeof(out) && value < 4096, 6);
    out[pos++] = hex[value >> 8];
    out[pos++] = hex[(value >> 4) & 15];
    out[pos++] = hex[value & 15];
}
void start(void) {
    for (D i = 0; i < Total; ++i)
        sample[i] = i < 256 ? i : extra[i - 256];
    first[Total] = second[Total] = 0xabcd;
    CHECK(GetStringTypeW(1, sample, Total, first), 1);
    CHECK(GetStringTypeExW(0x411, 1, sample, Total, second), 2);
    CHECK(first[Total] == 0xabcd && second[Total] == 0xabcd, 3);
    D total = 0;
    for (D i = 0; i < Total; ++i) {
        CHECK(first[i] == second[i], 4);
        total += (i + 1) * first[i];
    }
    append("weighted=");
    number(total);
    append(" latin=");
    for (D i = 160; i < 256; ++i)
        bits(first[i]);
    append(" extra=");
    for (D i = 256; i < Total; ++i)
        bits(first[i]);
    finish(0);
}
