#include "../normforms/api.h"
API H GetModuleHandleW(const W *);
static void module(const W *name) {
    H h = GetModuleHandleW(name);
    note(h != 0);
    note(h && GetProcAddress(h, "NormalizeString"));
    note(h && GetProcAddress(h, "IsNormalizedString"));
}
static void size(int form, const W *s, int n) {
    SetLastError(Marker);
    note(NormalizeString(form, s, n, 0, 0));
    note(GetLastError());
    check_form(form, s, n);
}
void start(void) {
    module(L"Normaliz.dll");
    module(L"Kernel32.dll");
    module(L"KernelBase.dll");
    static const int forms[] = {NFC, NFD, NFKC, NFKD};
    for (D j = 0; j < COUNT(forms); ++j) {
        int f = forms[j];
        size(f, L"\xff76\xff9e", -1);
        size(f, L"\x304c", -1);
        size(f, L"\xfdfa", 1);
        size(f, L"\xd834\xdd5e", 2);
        size(f, L"X\0Y", 3);
    }
    finish();
}
