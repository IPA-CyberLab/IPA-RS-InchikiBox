#include "../mwempty/api.h"

void start(void) {
    initialize();
    snapshot(0x200);
    snapshot(0x400);
    snapshot(0x800);
    snapshot(0x1000);
    snapshot(0x2000);
    snapshot(0x4000);
    snapshot(0x8000);
    snapshot(0xffff);
    check_wait(0, 0, 0x200, 0);
    check_wait(0, 0, 0x2000, 0);
    check_wait(0, 0, 0xffff, 0);
    check_wait(0, 0, 0x80000000, 0);
    posted();
    check_wait(0, 0, 0xffff, 0);
    check_wait(0, 0, 0x80000008, 0);
    peek(1);
    finish();
}
