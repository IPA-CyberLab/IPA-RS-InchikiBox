#include "../normforms/api.h"
static void test(int form, const W *s, int n, int capacity) {
    W out[12];
    for (D i = 0; i < COUNT(out); i++)
        out[i] = 0xaaaa;
    check_form(form, s, n);
    SetLastError(Marker);
    note(NormalizeString(form, s, n, out, capacity));
    note(GetLastError());
    for (D i = 0; i < 4; i++)
        note(out[i]);
    SetLastError(Marker);
    note(NormalizeString(form, s, n, 0, 0));
    note(GetLastError());
}
void start(void) {
    test(0, L"ABC", -1, 3);
    test(NFC, L"ABC", 0, 3);
    test(NFC, L"", -1, 1);
    test(NFC, L"ABC", -1, 3);
    test(NFD, L"\x304c", 1, 1);
    test(NFKC, L"X\xfb03", 2, 2);
    test(NFC, L"\xdc00", 1, 8);
    test(NFD, L"a\xd801", 2, 8);
    test(NFC, L"ab\xd801X", 4, 8);
    finish();
}
