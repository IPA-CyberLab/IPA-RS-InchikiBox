#include "../localeid/api.h"
static void map(U flags, const W *s, int cap) {
    reset();
    record(LCMapStringW(Japanese, flags, s, -1, data.w, cap), 5);
}
void start(void) {
    map(Upper | Lower, L"aBc Def!", 16);
    map(Upper | Lower, L"UPPER abc", 16);
    map(Upper | Lower, L"a-b.C_d", 16);
    map(Upper | Lower, L"i'm 3abc", 16);
    map(Upper | Lower, L"あbc ＡＢ", 16);
    map(Upper | Lower, L"ABC", 2);
    map(Upper | Lower, L"ABC", 0);
    map(Hira, L"カナ", 1);
    map(Kata, L"かな", 1);
    map(Upper | Full, L"abc", 2);
    map(Lower | Half, L"ABC", 2);
    map(Full, L"あいう", 2);
    map(Upper, L"あいう", 2);
    done();
}
