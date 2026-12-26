#include "../pageinfo/probe.h"
static void wc(U flags, const W *s, int cap, const char *sub, int track) {
    int fell = MARK;
    reset();
    note(WideCharToMultiByte(65001, flags, s, -1, (char *)data.b, cap, sub, track ? &fell : 0));
    note(GetLastError());
    note(data.x[0]);
    note(data.x[1]);
    note(fell);
}
void start(void) {
    static const W s[] = {'a', 0xd800, 'z', 0};
    static const W t[] = {'a', 0x65e5, 0};
    wc(0, t, 8, 0, 1);
    wc(0, t, 8, "!", 1);
    wc(0, s, 8, 0, 1);
    wc(0, s, 8, "!", 1);
    wc(0, s, 8, "!", 0);
    wc(0x80, s, 8, 0, 1);
    wc(0x80, s, 8, "!", 1);
    wc(0x400, t, 8, 0, 0);
    wc(0x400, s, 8, 0, 0);
    wc(0x10, t, 8, 0, 0);
    wc(0x200, t, 8, 0, 0);
    wc(1, t, 8, 0, 0);
    wc(0x80, s, 0, 0, 0);
    wc(0x80, s, 1, 0, 0);
    wc(0x80, s, 2, 0, 0);
    wc(0x80, s, 3, 0, 0);
    wc(0x80, s, 4, 0, 0);
    wc(0x80, s, 5, 0, 0);
    wc(0x80, s, 6, 0, 0);
    done();
}
