// Only our own names, never enumerate the host's registered formats.
#include "api.h"
static void name(D id, int len, int wide) {
    W w[32];
    char a[32];
    for (D i = 0; i < COUNT(a); i++) {
        w[i] = 0xaaaa;
        a[i] = (char)0xaa;
    }
    SetLastError(Marker);
    note(wide ? GetClipboardFormatNameW(id, w, len) : GetClipboardFormatNameA(id, a, len));
    note(GetLastError());
    for (D i = 0; i < 6; i++)
        note(wide ? w[i] : (Byte)a[i]);
}
void start(void) {
    SetLastError(Marker);
    D a = RegisterClipboardFormatA("IB.Txt");
    note(GetLastError());
    note(a >= 0xc000 && a <= 0xffff);
    note(RegisterClipboardFormatW(L"ib.txt") == a);
    note(RegisterClipboardFormatA("IB.Txt") == a);
    note(RegisterClipboardFormatW(L"IB.TXT") == a);
    D b = RegisterClipboardFormatW(L"IB.書式");
    note(b >= 0xc000 && b <= 0xffff);
    note(a != b);
    note(RegisterClipboardFormatW(L"ib.書式") == b);
    name(a, 1, 0);
    name(a, 4, 0);
    name(a, 7, 0);
    name(a, 1, 1);
    name(a, 4, 1);
    name(a, 6, 1);
    name(a, 7, 1);
    name(b, 32, 1);
    name(UnicodeText, 32, 0);
    name(UnicodeText, 32, 1);
    finish();
}
