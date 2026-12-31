// Record all 9 x 9 numeric pairs. Include the complete output slot so a
// successful conversion to a small type must preserve the adjacent bytes.
#include "report.h"
static void matrix(Q make) {
    CASE(1, Byte, 251, 0);
    CASE(2, short, -32001, 0);
    CASE(3, W, 64999, 0);
    CASE(4, int, -2147483647, 0);
    CASE(5, D, 4000000001u, 0);
    CASE(6, long long, -0x111111111111LL, 0);
    CASE(7, Q, 0xff123456789abcdeULL, 0);
    CASE(8, float, -2.75f, 0);
    CASE(9, double, 3.5, 0);
}
static void bounds(Q make) {
    CASE(4, int, 255, 8);
    CASE(4, int, 256, 8);
    CASE(4, int, -1, 8);
    CASE(5, D, 0x7fffffff, 11);
    CASE(5, D, 0x80000000, 11);
    CASE(6, long long, 0x7fffffffffffffffLL, 16);
    CASE(6, long long, (-0x7fffffffffffffffLL - 1), 13);
    CASE(7, Q, ~0ULL, 13);
    CASE(7, Q, ~0ULL, 16);
    CASE(9, double, 0.5, 11);
    CASE(9, double, 1.5, 11);
    CASE(9, double, 2.5, 11);
    CASE(9, double, -1.5, 11);
    CASE(9, double, -0.5, 12);
    CASE(9, double, 2147483647.5, 11);
    CASE(9, double, -2147483648.5, 11);
    CASE(9, double, 4294967296.0, 12);
    CASE(9, double, 18446744073709551616.0, 14);
    CASE(9, double, 1.0e40, 15);
    CASE(10, W, '8', 11);
    CASE(11, Byte, 1, 8);
    union {
        Q bits;
        double d;
    } special;
    special.bits = 0x7ff8000000000032ULL;
    CASE(9, double, special.d, 11);
    CASE(9, double, special.d, 15);
    special.bits = 0x7ff0000000000000ULL;
    CASE(9, double, special.d, 11);
    CASE(9, double, special.d, 15);
    Header header;
    Q h = 0;
    CHECK(!WindowsCreateStringReference(L"-23", 3, &header, &h) && matches(h, L"-23", 3), 31);
    CASE(12, Q, h, 11);
    CASE(12, Q, h, 12);
    CHECK(!WindowsDeleteString(h), 32);
    CHECK(!WindowsCreateStringReference(L"3.25", 4, &header, &h), 33);
    CASE(12, Q, h, 11);
    CASE(12, Q, h, 16);
    CHECK(!WindowsDeleteString(h), 34);
}
void start(void) {
    Q make = factory();
    matrix(make);
    bounds(make);
    numeric_report();
    release(make);
    RoUninitialize();
    finish(0);
}
