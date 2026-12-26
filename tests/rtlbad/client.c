// Compare partial UTF-8 sequences, illegal code points and tiny destinations.
// Pair code units so all output (including unchanged sentinel bytes) is visible.
#include "../rtlstrings/api.h"
static void test(const char *s, U n, U cap) {
    W out[4] = {0xaaaa, 0xbbbb, 0xcccc, 0xdddd};
    U size = 0xffffffff;
    note(RtlUTF8ToUnicodeN(out, cap, &size, (const B *)s, n));
    note(size);
    note(out[0] + ((U)out[1] << 16));
    note(out[2] + ((U)out[3] << 16));
}
#define T(s) test(s, sizeof(s) - 1, 8)
void start(void) {
    T("\xc0\xaf");
    T("\xc1\x80");
    T("\xc2");
    T("\x80\x81\xbf");
    T("\xc2\x41");
    T("\xe0\x80\x80");
    T("\xe0\x9f\xbf");
    T("\xe3\x81");
    T("\xe3\x81\x41");
    T("\xed\xa0\x80");
    T("\xed\xbf\xbf");
    T("\xf0\x80\x80\x80");
    T("\xf4\x90\x80\x80");
    T("\xf5\x80\x80\x80");
    T("\xff");
    T("\xf0\x9f\x82");
    T("\xf4\x8f\xbf\xbf");
    test("\xff\x41", 2, 2);
    test("\x41\xff", 2, 2);
    test("\xff", 1, 0);
    test("\xf0\x9f\x9a\x80", 4, 3);
    test("\xf0\x9f\x9a\x80", 4, 1);
    T("");
    finish();
}
