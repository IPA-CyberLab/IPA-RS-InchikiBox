#include "../localeid/api.h"
static void map(U flags, const char *s, int n, int cap) {
    reset();
    record(LCMapStringA(Japanese, flags, s, n, (char *)data.b, cap), 3);
}
void start(void) {
    map(Upper, "aBc", -1, 8);
    map(Lower, "aBc", 3, 8);
    map(Full, "A1", -1, 0);
    map(Full, "A1", -1, 1);
    map(Full, "A1", -1, 3);
    map(Full, "A1", -1, 4);
    map(Full, "A1", -1, 5);
    map(Full, "\xb6\xde\xca\xdf", -1, 8);
    map(Half, "\x83\x4b\x83\x70", -1, 8);
    map(Kata, "\x82\xaa\x82\xcf", -1, 8);
    map(Hira, "\x83\x4b\x83\x70", -1, 8);
    map(Hira | Full, "\xb6\xde\xca\xdf", -1, 8);
    map(Upper, "a\0b", 3, 8);
    map(Upper, "\x81", -1, 8);
    map(Upper | Half, "\x82\x81\x82\x62", -1, 8);
    map(0, "A", -1, 8);
    done();
}
