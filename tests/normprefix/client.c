#include "../normforms/api.h"
static void test(int form, const W *s, int n, int capacity) {
    W out[12];
    for (D i = 0; i < COUNT(out); i++)
        out[i] = 0xaaaa;
    SetLastError(Marker);
    note(NormalizeString(form, s, n, out, capacity));
    note(GetLastError());
    for (D i = 0; i < 6; i++)
        note(out[i]);
    check_form(form, s, n);
}
void start(void) {
    test(NFC, L"ABCDEF", 6, 1);
    test(NFC, L"ABCDEF", 6, 4);
    test(NFD, L"a\x304c\x304c", 3, 4);
    test(NFC, L"\x304b\x3099\x30cf\x309a", 4, 2);
    test(NFC, L"\x304b\x3099\x30cf\x309a", -1, 2);
    test(NFKD, L"\xfdfa", 1, 5);
    test(NFKC, L"\xff76\xff9e", 2, 1);
    test(NFC, L"X\xd83d\xde00Y", 4, 2);
    test(NFC, L"X\xd83d\xde00Y", 4, 3);
    finish();
}
