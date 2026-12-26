#include "../localeid/api.h"
static void map(const W *locale, U flags, const W *s) {
    reset();
    record(LCMapStringEx(locale, flags, s, -1, data.w, 40, 0, 0, 0), 5);
}
void start(void) {
    map(L"ja-JP", Lower, L"ABCｄＥＦ日");
    map(L"ja-JP", Upper, L"ABCｄＥＦ日");
    map(L"ja-JP", Full | Upper, L"AbcｄＥＦ日");
    map(L"ja-JP", Half | Lower, L"AbcｄＥＦ日");
    map(L"ja-JP", Upper, L"iıİßöé");
    map(L"ja-JP", Lower, L"IıİẞÖÉ");
    map(L"ja-JP", Upper, L"αΣωяЁ");
    map(L"ja-JP", Lower, L"αΣωЯЁ");
    map(L"ja-JP", Upper, L"Ａｂがßｶ");
    map(L"", Upper, L"Ａｂがßｶ");
    map(L"en-US", Upper, L"Ａｂがßｶ");
    map(L"ja", Kata, L"ひらがな");
    map(L"!!?", Upper, L"abc");
    done();
}
