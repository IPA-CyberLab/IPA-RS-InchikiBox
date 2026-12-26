#include "../pageinfo/probe.h"
static void utf(const char *s, int flags, int cap) {
    reset();
    note(MultiByteToWideChar(65001, flags, s, -1, data.w, cap));
    note(GetLastError());
    note(data.x[0]);
    note(data.x[1]);
}
void start(void) {
    utf("\xc0\xaf", 8, 4);
    utf("\xed\xa0\x80", 8, 4);
    utf("\xed\xa0", 0, 4);
    utf("\xed\xbf\xbfZ", 0, 4);
    utf("\x80\x80Z", 0, 4);
    utf("\xe0\x80\x80", 0, 4);
    utf("\xf4\x90\x80\x80", 0, 4);
    utf("\xf0\x80\x80\x80", 0, 4);
    utf("\xf0\x9f", 0, 4);
    utf("\xf0\x9f\x8d", 0, 4);
    utf("\xf0\x9f\x8d\xa3", 0, 1);
    utf("\xf0\x9f\x8d\xa3", 8, 1);
    utf("a\x80"
        "b",
        8, 1);
    utf("a\x80"
        "b",
        8, 2);
    utf("a\x80"
        "b",
        8, 3);
    utf("a\x80"
        "b",
        8, 0);
    utf("a\xe3\xa3Z", 8, 4);
    utf("\xed\xa0\x80", 8, 0);
    utf("\x80", 1, 4);
    utf("\x80", 9, 4);
    utf("\x80", 2, 4);
    utf("\x80", 4, 4);
    utf("\x80", 0x10, 4);
    done();
}
