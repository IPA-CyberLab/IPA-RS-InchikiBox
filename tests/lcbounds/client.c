#include "../localeid/api.h"
static void map(U flags, const W *s, int n, int cap) {
    reset();
    record(LCMapStringW(Japanese, flags, s, n, data.w, cap), 3);
}
static void overlap(U flags) {
    reset();
    data.w[0] = 'a';
    data.w[1] = 0xff76;
    data.w[2] = 0xff9e;
    data.w[3] = 0;
    record(LCMapStringEx(L"ja-JP", flags, data.w, -1, data.w, 10, 0, 0, 0), 3);
}
void start(void) {
    map(0, L"abc", -1, 6);
    map(1, L"abc", -1, 6);
    map(Hira | Kata, L"abc", -1, 6);
    map(Half | Full, L"abc", -1, 6);
    map(Upper | Lower, L"abc", -1, 6);
    map(Full, L"abc", 0, 6);
    map(Upper, L"abc", -1, 0);
    map(Upper, L"abc", -1, 2);
    map(Upper, L"abc", -1, 3);
    map(Upper, L"abc", -1, 4);
    map(Upper, L"a\0b", 3, 6);
    map(Half, L"ガパ", -1, 0);
    map(Half, L"ガパ", -1, 3);
    map(Half, L"ガパ", -1, 4);
    map(Half, L"ガパ", -1, 5);
    map(Full, L"ｶﾞﾊﾟ", -1, 2);
    overlap(Upper);
    overlap(Full);
    overlap(Half);
    done();
}
