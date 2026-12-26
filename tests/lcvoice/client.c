#include "../localeid/api.h"
static void map(U flags, const W *s) {
    reset();
    record(LCMapStringEx(L"ja-JP", flags, s, -1, data.w, 40, 0, 0, 0), 5);
}
void start(void) {
    map(Full, L"か\u3099は\u309aう\u3099");
    map(Full, L"か゛は゜う゛");
    map(Full, L"かﾞはﾟうﾞ");
    map(Full, L"カ\u3099ハ\u309aウ\u3099");
    map(Full, L"カ゛ハ゜ウ゛");
    map(Full, L"カﾞハﾟウﾞ");
    map(Full, L"ｶ\u3099ﾊ\u309aｳ\u3099");
    map(Full, L"ｶ゛ﾊ゜ｳ゛");
    map(Full, L"あﾞＡﾟﾞﾟ");
    map(Half, L"ガカ\u3099カ゛");
    map(Half, L"カﾞハﾟ゛゜");
    map(Kata, L"か\u3099は\u309aう\u3099");
    map(Hira, L"カ\u3099ハ\u309aウ\u3099");
    done();
}
