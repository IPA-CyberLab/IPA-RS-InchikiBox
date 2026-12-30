// BMP noncharacters, private use, boundary points and non-BMP plane ends.
#include "../normforms/api.h"
static void test(int form, const W *s, int n) {
    W out[6] = {Marker, Marker};
    check_form(form, s, n);
    SetLastError(Marker);
    note(NormalizeString(form, s, n, out, COUNT(out)));
    note(GetLastError());
    note(out[0]);
    note(out[1]);
}
void start(void) {
    test(NFC, L"\xfdcf", 1);
    test(NFC, L"\xfdd0", 1);
    test(NFD, L"\xfdd1", 1);
    test(NFKC, L"\xfdef", 1);
    test(NFKD, L"\xfdf0", 1);
    test(NFC, L"\xfffd", 1);
    test(NFC, L"\xfffe", 1);
    test(NFC, L"\xffff", 1);
    test(NFC, L"\xe000", 1);
    test(NFC, L"\xd83f\xdffd", 2);
    test(NFC, L"\xd83f\xdffe", 2);
    test(NFD, L"\xd83f\xdfff", 2);
    test(NFKC, L"\xdbff\xdffd", 2);
    test(NFKD, L"\xdbff\xdffe", 2);
    test(NFC, L"\xdbff\xdfff", 2);
    finish();
}
