#include "../pageinfo/probe.h"
static void narrow(W cp, const char *s, U n) {
    reset();
    for (U i = 0; i < n; i++) {
        const char *next = CharNextExA(cp, s + i, 0);
        const char *prev = CharPrevExA(cp, s, s + i, 0);
        note((U)((Q)next - (Q)s));
        note((U)((Q)prev - (Q)s));
        if (cp == 932 && GetACP() == 932)
            CHECK(next == CharNextA(s + i) && prev == CharPrevA(s, s + i), 2);
    }
    note(GetLastError());
}
void start(void) {
    static const char sjis[] = "A\x93\xfa\x96\x7b\x8c\xea\xb1\x82\x82Z\x81";
    static const char broken[] = "\x81 \x81\x7f\xfc\xfc\xfd\x81";
    static const char utf8[] = "A\xe6\x97\xa5\xf0\x9f\x8d\xa3";
    static const W wide[] = {'a',    0x301,  0x300,  0x304b, 0x3099, 0xd83c,
                             0xdf63, 0xfe0f, 0x65e5, 0xd83c, 'Z',    0};
    narrow(932, sjis, sizeof sjis);
    narrow(932, broken, sizeof broken);
    narrow(65001, utf8, sizeof utf8);
    reset();
    for (U i = 0; i < COUNT(wide); i++) {
        note((U)(CharNextW(wide + i) - wide));
        note((U)(CharPrevW(wide, wide + i) - wide));
    }
    note(GetLastError());
    done();
}
