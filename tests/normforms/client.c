#include "api.h"
static void test(int form, const W *s, int n) {
    W out[32];
    for (D i = 0; i < COUNT(out); i++)
        out[i] = 0xaaaa;
    check_form(form, s, n);
    SetLastError(Marker);
    int result = NormalizeString(form, s, n, out, COUNT(out));
    note(result);
    note(GetLastError());
    for (D i = 0; i < 5; i++)
        note(out[i]);
    check_form(form, out, result > 0 && result <= (int)COUNT(out) ? result : 1);
}
void start(void) {
    test(NFC, L"\x304b\x3099\x30cf\x309a", -1);
    test(NFD, L"\x304c\x30d1", -1);
    test(NFKC, L"\xff76\xff9e\xff21\x2460", 4);
    test(NFKD, L"\xff8a\xff9f\xfb01", 3);
    test(NFC, L"\x1100\x1161\x11a8", 3);
    test(NFD, L"\xd834\xdd5e", 2);
    test(NFC, L"e\x0301\0o\x0308", 5);
    test(NFD, L"a\x0315\x0300\x05ae\x0301", 5);
    finish();
}
