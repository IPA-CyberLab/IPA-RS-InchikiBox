#include "../mwempty/api.h"
void start(void) {
    initialize();
    posted();
    snapshot(0x4000);
    check_wait(0, 0, 0x4000, 0);
    poll(0);
    snapshot(PostedMask);
    peek(1);
    finish();
}
