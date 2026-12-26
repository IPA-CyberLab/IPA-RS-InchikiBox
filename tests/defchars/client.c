#include "../pageinfo/probe.h"
static void encode(const W *s, int n, int cap, const char *sub, U flags) {
    int fell = MARK;
    reset();
    note(WideCharToMultiByte(932, flags, s, n, (char *)data.b, cap, sub, &fell));
    note(GetLastError());
    note(data.x[0]);
    note(data.x[1]);
    note(fell);
}
void start(void) {
    static const W s[] = {0x2603, 0x65e5, 'a', 0};
    static const W t[] = {0x65e5, 0x2603, 'a', 0};
    static const W u[] = {'?', 0x2603, 0x2603, 0};
    const char sub[] = "\x81\xac";
    for (int cap = 0; cap <= 6; cap++)
        encode(s, -1, cap, sub, 0x400);
    encode(s, 1, 1, sub, 0x400);
    encode(s, 1, 2, sub, 0x400);
    encode(s, 1, 3, sub, 0x400);
    encode(s, -1, 8, sub, 0);
    encode(t, -1, 1, sub, 0x400);
    encode(t, -1, 2, sub, 0x400);
    encode(t, -1, 3, sub, 0x400);
    encode(t, -1, 4, sub, 0x400);
    encode(t, -1, 8, sub, 0x400);
    encode(u, -1, 8, sub, 0x400);
    encode(u, -1, 8, "!", 0x400);
    encode(u, -1, 8, "XY", 0x400);
    done();
}
