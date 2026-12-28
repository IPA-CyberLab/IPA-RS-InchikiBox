// Fixed, non-sensitive inputs only. Windows and Linux run the same image.
#include "../msipkg/output.h"
API D GetLastError(void);
API void SetLastError(D);
API int lstrlenA(const char *);
API int lstrlenW(const W *);
API int lstrcmpW(const W *, const W *);
API int lstrcmpiW(const W *, const W *);
API int GetStringTypeW(D, const W *, int, W *);
API int GetStringTypeExW(D, D, const W *, int, W *);
API int CompareStringW(D, D, const W *, int, const W *, int);
API int CompareStringEx(const W *, D, const W *, int, const W *, int, void *, void *, Q);
static D direction(int x) {
    return x == 0 ? 2 : x < 0 ? 1 : 3;
}
static void classify(D flag, const W *p, D length) {
    W a[64], b[64];
    CHECK(length < 64, 11);
    a[length] = b[length] = 0xbabe;
    SetLastError(73);
    CHECK(GetStringTypeW(flag, p, -1, a), 12);
    CHECK(GetStringTypeExW(0x411, flag, p, length, b), 13);
    CHECK(a[length] == 0xbabe && b[length] == 0xbabe, 14);
    append(" c");
    number(flag);
    append("=");
    for (D i = 0; i < length; i++) {
        CHECK(a[i] == b[i], 15);
        if (i)
            append(",");
        number(a[i]);
    }
}
void start(void) {
    static const W symbols[] = L"AFGafg0 \t\n\r-+.$_=\\:@!()'~　Ａａ０あアｱ日ー々。゛";
    static const W jp[] = {0x65e5, 0xd83d, 0xde00, 0x672c, 0, 0x41};
    append("len=");
    number(lstrlenW(jp));
    append(",");
    number(lstrlenA("\x93\xfa\x96\x7b"));
    append(",");
    number(lstrlenA(""));
    append(",");
    number(lstrlenW(L""));
    append(" cmp=");
    number(direction(lstrcmpW(L"ABC", L"ABC")));
    number(direction(lstrcmpW(L"x", L"X")));
    number(direction(lstrcmpiW(L"x", L"X")));
    number(direction(lstrcmpiW(L"abc", L"Abcd")));
    number(direction(lstrcmpW(L"T2", L"T10")));
    number(direction(lstrcmpW(L"Ab", L"az")));
    number(direction(lstrcmpW(L"日本", L"日本語")));
    number(direction(lstrcmpiW(L"ファイル", L"ファイル")));
    number(CompareStringW(0x411, 1, L"App", 3, L"aPPs", 3));
    number(CompareStringW(0x411, 0x10000, L"カタカナ", -1, L"かたかな", -1));
    number(CompareStringEx(L"ja-JP", 0x20000, L"ｶﾀｶﾅ", -1, L"カタカナ", -1, 0, 0, 0));
    number(CompareStringEx(L"ja-JP", 0x30001, L"ｶﾞＡ", -1, L"がa", -1, 0, 0, 0));
    number(CompareStringW(0x411, 0, L"A\0B", 3, L"AB", 2));
    number(CompareStringW(0x411, 0, L"ABC", 0, L"", 0));
    classify(1, symbols, sizeof(symbols) / 2);
    classify(4, symbols, sizeof(symbols) / 2);
    W tmp[4] = {3, 4, 5, 6};
    SetLastError(73);
    append(" zero=");
    number(GetStringTypeW(1, jp, 0, tmp));
    append(",");
    number(GetLastError());
    SetLastError(73);
    append(" bad=");
    number(GetStringTypeW(7, jp, 1, tmp));
    append(",");
    number(GetLastError());
    append(",");
    number(tmp[0]);
    append(",");
    number(tmp[1]);
    finish(0);
}
