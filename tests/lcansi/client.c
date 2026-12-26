#include "../localeid/api.h"
static void narrow(U type, int cap) {
    reset();
    record(GetLocaleInfoA(Japanese, Stock | type, (char *)data.b, cap), 3);
}
void start(void) {
    narrow(0x5c, 0);
    narrow(0x5c, 5);
    narrow(0x5c, 6);
    narrow(0x59, 85);
    narrow(0x5a, 85);
    narrow(0x1004, 85);
    narrow(4, 85);
    narrow(4, 6);
    narrow(8, 85);
    narrow(0x14, 85);
    narrow(0x1f, 85);
    narrow(0x1004 | Number, 4);
    narrow(0x1004 | Number, 3);
    narrow(0x1004 | Number, 0);
    narrow(0x5c | Number, 8);
    for (int i = 0; i <= 2; i++) {
        reset();
        record(GetLocaleInfoW(Japanese, 0x5c, data.w, 3 * i), 3);
    }
    done();
}
