#include "../mwempty/api.h"

void start(void) {
    initialize();
    posted();
    snapshot(PostedMask);
    poll(0);
    legacy(0, 0, 0, PostBit);
    poll(Available);
    peek(1);
    snapshot(PostedMask);
    finish();
}
