#include "../startinfo/api.h"
static H prior[2];
static void inspect(int wide, unsigned char byte) {
    Startup s;
    volatile unsigned char *p = (volatile unsigned char *)&s;
    for (U i = 0; i < sizeof s; ++i)
        p[i] = byte;
    snapshot(&s, wide);
    note(s.reserved != 0);
    note(!s.count);
    note(s.blob != 0);
    note(s.reserved == (H)0x5151515151515151ull);
    note(s.count == 0x5151);
    note(s.blob == (H)0x5151515151515151ull);
    if (byte)
        note(s.reserved == prior[wide]);
    prior[wide] = s.reserved;
}
void start(void) {
    inspect(1, 0);
    inspect(0, 0);
    inspect(1, 81);
    inspect(0, 81);
    done();
}
