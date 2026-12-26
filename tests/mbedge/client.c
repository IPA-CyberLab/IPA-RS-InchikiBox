#include "../pageinfo/probe.h"
static void decode(U cp, U flags, const char *s, int len, int cap) {
    reset();
    note(MultiByteToWideChar(cp, flags, s, len, data.w, cap));
    note(GetLastError());
    note(data.x[0]);
    note(data.x[1]);
}
void start(void) {
    decode(932, 0, "A\x93\xfaZ", -1, 4);
    decode(932, 1, "A\x93\xfaZ", -1, 4);
    decode(932, 0, "A\x93\xfaZ", -1, 0);
    decode(932, 0, "A\x93\xfaZ", -1, 2);
    decode(932, 8, "A\x93\xfaZ", -1, 3);
    decode(932, 0, "\x82 Z", -1, 4);
    decode(932, 0, "\x82\x7fZ", -1, 4);
    decode(932, 0, "\x81", -1, 4);
    decode(932, 0, "\x81", 1, 4);
    decode(932, 0, "\x81\0Z", 3, 4);
    decode(932, 0, "\x81\xadZ", -1, 4);
    decode(932, 8, "A\x82 Z", -1, 4);
    decode(932, 8, "A\x81", -1, 4);
    decode(932, 8, "\x81\xad", 2, 0);
    decode(932, 8, "\x80\xa0\xfd", 3, 4);
    decode(65001, 0, "\xe3\x81Z", -1, 4);
    decode(65001, 0, "\xed\xa0\x80", -1, 4);
    decode(65001, 0, "\xc0\xaf", -1, 4);
    decode(65001, 0, "A\xf0\x9f\x8d\xa3", -1, 2);
    decode(65001, 8, "A\xf0\x9f\x8d\xa3", -1, 3);
    decode(65001, 8, "A\x80Z", -1, 4);
    decode(65001, 1, "X", -1, 4);
    decode(0xfffe, 0, "X", -1, 4);
    done();
}
