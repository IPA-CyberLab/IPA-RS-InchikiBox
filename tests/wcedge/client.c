#include "../pageinfo/probe.h"
static void encode(U cp, U flags, const W *s, int length, int cap, const char *replacement) {
    reset();
    int fallback = MARK;
    note(WideCharToMultiByte(cp, flags, s, length, (char *)data.b, cap, replacement,
                             cp == 65001 ? 0 : &fallback));
    note(GetLastError());
    note(data.x[0]);
    note(data.x[1]);
    note(fallback);
}
void start(void) {
    static const W japan[] = {'A', 0x65e5, 'Z', 0};
    static const W emoji[] = {'A', 0xd83c, 0xdf63, 'Z', 0};
    static const W lone[] = {'A', 0xd83c, 'Z', 0};
    static const W currency[] = {0xa5, 0x203e, 0x301c, 0};
    encode(932, 0, japan, -1, 8, 0);
    encode(932, 0, japan, -1, 0, 0);
    encode(932, 0, japan, -1, 2, 0);
    encode(932, 0, japan, -1, 4, 0);
    encode(932, 0, emoji, -1, 8, 0);
    encode(932, 0, emoji, -1, 8, "!");
    encode(932, 0x400, emoji, -1, 8, "\x81\xac");
    encode(932, 0x400, emoji, -1, 0, "!");
    encode(932, 0x400, lone, -1, 2, "\x81\xac");
    encode(932, 0x400, lone, -1, 8, "!");
    encode(932, 0x400, currency, -1, 8, 0);
    encode(932, 0x80, japan, 4, 8, 0);
    encode(65001, 0, lone, -1, 8, 0);
    encode(65001, 0x80, lone, -1, 8, 0);
    encode(65001, 0, emoji, -1, 4, 0);
    encode(65001, 0, emoji, -1, 6, 0);
    encode(65001, 0x80, emoji, -1, 0, 0);
    encode(65001, 0, japan, -1, 8, "!");
    encode(0xfffe, 0, japan, -1, 8, 0);
    done();
}
