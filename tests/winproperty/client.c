// Exercise the ABI with real integer, floating-point and aggregate arguments.
#include "api.h"
int _fltused;
#define NEW(slot, T, v) CALL(make, slot, D (*)(Q, T, Q *))(make, v, &result)
#define ROUNDTRIP(slot, T, k, n, ...)                                                              \
    do {                                                                                           \
        T arg = __VA_ARGS__;                                                                       \
        Q result = 0;                                                                              \
        CHECK(!NEW(slot, T, arg), 10 + slot);                                                      \
        Q p = value(result, k, n);                                                                 \
        Byte received[17];                                                                         \
        received[sizeof(T)] = 0xa1;                                                                \
        CHECK(!CALL(p, slot + (slot < 19), Read)(p, received) &&                                   \
                  same(received, &arg, sizeof arg) && received[sizeof(T)] == 0xa1,                 \
              40 + slot);                                                                          \
        release(p);                                                                                \
    } while (0)
static void scalars(Q make) {
    ROUNDTRIP(7, Byte, 1, 1, 245);
    ROUNDTRIP(8, short, 2, 1, -23456);
    ROUNDTRIP(9, W, 3, 1, 64809);
    ROUNDTRIP(10, int, 4, 1, -12345678);
    ROUNDTRIP(11, D, 5, 1, 4012345678u);
    ROUNDTRIP(12, long long, 6, 1, -0x1234567890abcdefLL);
    ROUNDTRIP(13, Q, 7, 1, 0xffff123456789abcULL);
    ROUNDTRIP(14, float, 8, 1, -2.125f);
    ROUNDTRIP(15, double, 9, 1, 1.234567890123);
    ROUNDTRIP(16, W, 10, 0, 0x65e5);
    ROUNDTRIP(17, Byte, 11, 0, 1);
    ROUNDTRIP(20, Iid, 16, 0, property);
    ROUNDTRIP(21, Time, 14, 0, {132012345678901234LL});
    ROUNDTRIP(22, Time, 15, 0, {-123456789012345LL});
    ROUNDTRIP(23, Pair, 17, 0, {-3.75f, 4.125f});
    ROUNDTRIP(24, Pair, 18, 0, {50.5f, 60.25f});
    ROUNDTRIP(25, Rect, 19, 0, {-15.5f, 1.5f, 3.75f, 101.125f});
}
static Q reference_value(Q make) {
    W text[] = {0x6771, 0, 0x4eac, 0};
    Header header;
    Q ref = 0, result = 0;
    CHECK(!WindowsCreateStringReference(text, 3, &header, &ref), 70);
    CHECK(!NEW(18, Q, ref), 71);
    CHECK(!WindowsDeleteString(ref), 72);
    return value(result, 12, 0);
}
static void strings(Q make) {
    Q p = reference_value(make), h = 0, other = 0;
    CHECK(!CALL(p, 19, Read)(p, &h) && !CALL(p, 19, Read)(p, &other), 73);
    int n = 10;
    field(CALL(p, 11, Read)(p, &n));
    release(p);
    CHECK(!WindowsDeleteString(h) && matches(other, L"\x6771\0\x4eac", 3), 74);
    CHECK(!WindowsDeleteString(other), 75);
}
static void cases(Q make) {
    Q result = 0;
    D hr = CALL(make, 6, Read)(make, &result);
    field(hr);
    field(!!result);
    if (!hr && result) {
        Q p = value(result, 0, 0);
        release(p);
    }
    result = 0;
    CHECK(!NEW(10, int, -12345), 76);
    Q p = value(result, 4, 1);
    result = 0;
    hr = NEW(19, Q, p);
    field(hr);
    field(!!result);
    if (!hr && result)
        release(result);
    result = 0;
    hr = NEW(19, Q, 0);
    field(hr);
    field(!!result);
    if (!hr && result)
        release(result);
    Q s = 0;
    hr = CALL(p, 19, Read)(p, &s);
    field(hr);
    if (!hr)
        CHECK(!WindowsDeleteString(s), 77);
    for (D slot = 8; slot <= 18; ++slot) {
        Q v = 0;
        hr = CALL(p, slot, Read)(p, &v);
        field(hr);
        field(hr ? 0 : (D)v);
        field(hr ? 0 : (D)(v >> 32));
    }
    release(p);
}
void start(void) {
    Q make = factory();
    scalars(make);
    strings(make);
    cases(make);
    numeric_report();
    release(make);
    RoUninitialize();
    finish(0);
}
