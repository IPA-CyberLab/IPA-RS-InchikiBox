#include "../pageinfo/probe.h"
static void sj(const char *s, int n, int cap) {
    reset();
    note(MultiByteToWideChar(932, 8, s, n, data.w, cap));
    note(GetLastError());
    note(data.x[0]);
    note(data.x[1]);
}
void start(void) {
    sj("\x80", -1, 4);
    sj("\xa0", -1, 4);
    sj("\xfd", -1, 4);
    sj("\xfe", -1, 4);
    sj("\xff", -1, 4);
    sj("\xf0\x40", -1, 4);
    sj("\xf9\xfc", -1, 4);
    sj("\x81\x45", -1, 4);
    sj("\x81\xad", -1, 4);
    sj("\x81\x7f", -1, 4);
    sj("\x81\xfd", -1, 4);
    sj("\x81%", -1, 4);
    sj("\x81", -1, 4);
    sj("\x81", 1, 4);
    sj("\x81\0A", 3, 4);
    sj("AB\x81", 3, 4);
    sj("AB\x81", 3, 2);
    sj("A\x81", 2, 0);
    sj("A\x82 Z", 4, 1);
    sj("A\x82 Z", 4, 2);
    sj("A\x82 Z", 4, 0);
    sj("\x81\xad", 2, 1);
    sj("\x81\xad", 2, 2);
    done();
}
