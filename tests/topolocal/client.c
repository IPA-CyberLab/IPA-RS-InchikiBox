// Virtual workstation only. Hardware topology is not fixed on reference machines.
#include "../topocpu/api.h"
static _Alignas(8) B results[520];
static Logical legacy[7];
static U scalar(U kind) {
    U n = 0;
    CHECK(!GetLogicalProcessorInformationEx(kind, 0, &n) && GetLastError() == 122 && n > 0 &&
              n < sizeof results,
          1);
    U need = n;
    for (U i = 0; i < sizeof results; ++i)
        results[i] = 0x51;
    CHECK(!GetLogicalProcessorInformationEx(kind, results, &(U){n - 1}) && GetLastError() == 122,
          2);
    CHECK(results[n - 1] == 0x51, 3);
    CHECK(GetLogicalProcessorInformationEx(kind, results, &n) && need == n && results[n] == 0x51,
          4);
    return n;
}
static void cache(U index, const B *p) {
    U level = p[0], ways = p[1], line = *(const W *)(p + 2);
    U size = *(const U *)(p + 4), kind = *(const U *)(p + 8);
    CHECK(level == (index == 2 ? 2u : 1u) && kind == 2 - index, 10);
    CHECK(ways == 8 && line == 64 && size == (index == 2 ? 262144u : 32768u), 11);
    note(level);
    note(kind);
    note(size);
#ifdef _M_X64
    U a = 4, b, c = index, d;
    __asm__ volatile("cpuid" : "+a"(a), "=b"(b), "+c"(c), "=d"(d));
    CHECK((a & 31) == 3 - kind && (a >> 5 & 7) == level && (a >> 14) == 0, 12);
    CHECK((b & 4095) + 1 == line && 1 + (b >> 22) == ways && !(b >> 12 & 1023), 13);
    CHECK((c + 1) * line * ways == size && d == 0, 14);
#endif
}
void start(void) {
    CHECK(GetActiveProcessorGroupCount() == 1 && GetActiveProcessorCount(0) == 1, 5);
    U n = sizeof legacy;
    CHECK(GetLogicalProcessorInformation(legacy, &n) && n == 6 * 32, 6);
    U caches = 0;
    for (U i = 0; i < 6; ++i) {
        CHECK(legacy[i].mask == 1, 7);
        if (legacy[i].kind == 2)
            cache(caches++, (const B *)legacy[i].detail);
    }
    CHECK(caches == 3, 8);
    for (U kind = 0; kind < 8; ++kind) {
        U bytes = scalar(kind);
        CHECK(bytes == (kind == 4 ? 80u : kind == 2 ? 168u : 48u), 9);
        if (kind == 4) {
            CHECK(results[32] == 1 && results[33] == 1 && *(Word *)(results + 72) == 1, 15);
            continue;
        }
        U offset = kind == 2 ? 40 : 32;
        for (U at = 0; at < bytes; at += offset + 16) {
            B *p = results + at;
            CHECK(*(W *)(p + offset - 2) == 1 && *(Word *)(p + offset) == 1, 16);
            CHECK(*(Word *)(p + offset + 8) == 0, 17);
            if (kind == 2)
                cache(at / 56, p + 8);
        }
    }
    CHECK(scalar(65535) == 488, 18);
#ifdef _M_X64
    U a = 4, b, c = 3, d;
    __asm__ volatile("cpuid" : "+a"(a), "=b"(b), "+c"(c), "=d"(d));
    CHECK(!(a | b | c | d), 19);
#endif
    done();
}
