// Compare conversion at representable neighbors and just beyond the
// positive limit, for both scalar floating formats and both signednesses.
#include "../winnum/report.h"
void start(void) {
    Q make = factory();
    CASE(4, int, 0x7fffffff, 15);
    CASE(4, int, 0x7ffffffe, 15);
    CASE(4, int, -2147483647, 15);
    CASE(5, D, 0xffffffffu, 15);
    CASE(5, D, 0xfffffffeu, 15);
    CASE(5, D, 0x1000001, 15);
    CASE(6, long long, 0x7fffffffffffffffLL, 15);
    CASE(6, long long, 0x7ffffffffffffffeLL, 15);
    CASE(6, long long, 0x7ffffffffffffffeLL, 16);
    CASE(6, long long, -0x7fffffffffffffffLL, 16);
    CASE(7, Q, ~0ULL, 15);
    CASE(7, Q, ~1ULL, 15);
    CASE(7, Q, ~1ULL, 16);
    CASE(7, Q, (1ULL << 53) + 1, 16);
    CASE(7, Q, (1ULL << 53) + 2, 16);
    CASE(8, float, 0x1p31f, 11);
    CASE(8, float, -0x1p31f, 11);
    CASE(8, float, 0x1p32f, 12);
    CASE(8, float, 0x1.fffffep31f, 12);
    CASE(8, float, 0x1.000002p32f, 12);
    CASE(8, float, 0x1p63f, 13);
    CASE(8, float, 0x1p64f, 14);
    CASE(8, float, 0x1.fffffep63f, 14);
    CASE(8, float, 0x1.000002p64f, 14);
    CASE(9, double, 0x1p63, 13);
    CASE(9, double, -0x1p63, 13);
    CASE(9, double, -0x1.0000000000001p63, 13);
    CASE(9, double, 0x1.fffffffffffffp62, 13);
    CASE(9, double, 0x1.fffffffffffffp63, 14);
    CASE(9, double, 0x1.0000000000001p64, 14);
    CASE(9, double, 0x1p32, 12);
    CASE(9, double, 0x1.fffffffep31, 12);
    CASE(9, double, 0x1p31, 11);
    CASE(9, double, -0.0, 14);
    CASE(9, double, -0.125, 14);
    CASE(9, double, 0x1p-1074, 13);
    union {
        Q raw;
        double d;
    } v;
    v.raw = 0x7ff8000000000123ULL;
    CASE(9, double, v.d, 14);
    v.raw = 0x7ff0000000000000ULL;
    CASE(9, double, v.d, 14);
    // String properties have separate coercion rules even when the
    // text represents an integer exactly.
    Header header;
    Q h = 0;
    static const W limit[] = L"9223372036854775808";
    CHECK(!WindowsCreateStringReference(limit, LENGTH(limit), &header, &h) &&
              matches(h, limit, LENGTH(limit)),
          31);
    CASE(12, Q, h, 13);
    CASE(12, Q, h, 14);
    CASE(12, Q, h, 16);
    CHECK(!WindowsDeleteString(h), 32);
    numeric_report();
    release(make);
    RoUninitialize();
    finish(0);
}
