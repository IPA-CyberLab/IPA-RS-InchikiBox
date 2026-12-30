#include "../normforms/api.h"
static void test(int form, const W *s, int n) {
    W out[32];
    for (D i = 0; i < COUNT(out); i++)
        out[i] = 0xaaaa;
    SetLastError(Marker);
    note(NormalizeString(form, s, n, out, 32));
    note(GetLastError());
    for (D i = 0; i < 6; i++)
        note(out[i]);
    check_form(form, s, n);
}
void start(void) {
    test(NFC, L"A\x0305\x0301", 3);
    test(NFC, L"a\x0315\x0300", 3);
    test(NFD, L"\x0315\x0300\x0316\x0301", 4);
    test(NFKC, L"\x212b\x2460\x33cd", 3);
    test(NFKD, L"\x30f7\x30f8", 2);
    test(NFD, L"\xfffeX", 2);
    test(NFC, L"Y\xffff", 2);
    test(NFD, L"X\xd801\xdc00\xdc00", 4);
    test(NFC, L"\x304b\x3099\xdc00", 3);
    finish();
}
