#include "../localeid/api.h"
static void info(U id, U type) {
    reset();
    record(GetLocaleInfoW(id, Stock | type, data.w, 85), 3);
}
void start(void) {
    info(Japanese, 0x999 | Number);
    info(Japanese, 0x999);
    info(US, 0x999 | Number);
    info(US, 0x999);
    info(0x7f, 0x999 | Number);
    info(0x7f, 0x999);
    info(0x11, 0x999 | Number);
    info(0x11, 0x999);
    info(Japanese, 0x998 | Number);
    info(Japanese, 0x99a | Number);
    info(Japanese, 0x999 | Number);
    info(Japanese, 0x1004 | Number);
    info(US, 0x1004 | Number);
    info(0x7f, 0x1004 | Number);
    info(Japanese, 0x13);
    info(Japanese, 3);
    info(Japanese, 0x11);
    info(Japanese, 0x12);
    info(Japanese, 0x25);
    done();
}
