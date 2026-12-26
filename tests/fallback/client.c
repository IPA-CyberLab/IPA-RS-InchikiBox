#include "../pageinfo/probe.h"
void start(void) {
    static const W chars[] = {0xa5,   0x203e, 0x301c, 0xff5e, 0x2016, 0x2225, 0x2212, 0xff0d,
                              0xa2,   0xa3,   0xac,   0xa0,   0xe9,   0x2014, 0x2015, 0x2011,
                              0xffe5, 0x5c,   0x7e,   0x3099, 0x00b7, 0xfffd, 0x3f};
    for (U i = 0; i < COUNT(chars); i++) {
        int replaced = MARK;
        reset();
        note(WideCharToMultiByte(932, 0, chars + i, 1, (char *)data.b, 4, "!", &replaced));
        note(GetLastError());
        note(data.x[0]);
        note(replaced);
    }
    done();
}
