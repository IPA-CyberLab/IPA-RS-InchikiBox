#include "../localeid/api.h"
static void cmp(const W *a, int na, const W *b, int nb, int fold) {
    reset();
    record(CompareStringOrdinal(a, na, b, nb, fold), 0);
}
static void pair(const W *a, const W *b) {
    cmp(a, -1, b, -1, 0);
    cmp(a, -1, b, -1, 1);
}
void start(void) {
    pair(L"abc", L"ABC");
    pair(L"あ", L"ア");
    pair(L"ガ", L"カ\u3099");
    pair(L"ｶ", L"カ");
    pair(L"Ａ", L"ａ");
    pair(L"A", L"Ａ");
    pair(L"ｱ", L"ｱア");
    pair(L"日本", L"日本語");
    pair(L"日", L"月");
    pair(L"🙂", L"😃");
    pair(L"🍣", L"\ue000");
    pair(L"é", L"É");
    pair(L"ß", L"SS");
    pair(L"I", L"ı");
    pair(L"i", L"İ");
    pair(L"σ", L"Σ");
    pair(L"ς", L"Σ");
    pair(L"ё", L"Ё");
    pair(L"", L"");
    cmp(L"a\0B", 3, L"a\0b", 3, 1);
    cmp(L"a\0B", 3, L"a\0b", 3, 0);
    cmp(L"a\0B", -1, L"a\0b", 3, 0);
    cmp(L"A", 0, L"A", -1, 0);
    cmp(L"A", -2, L"A", -1, 0);
    cmp(L"a", -1, L"A", -1, 2);
    cmp(0, 0, L"A", -1, 1);
    cmp(L"A", -1, 0, 0, 0);
    done();
}
