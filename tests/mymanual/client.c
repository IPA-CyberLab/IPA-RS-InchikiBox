#include "../mwempty/api.h"

void start(void) {
    initialize();
    CHECK(PostMessageW(0, 18, 23, 7), 90);
    poll(0);
    peek(0);
    peek(1);
    snapshot(PostedMask);
    peek(1);
    snapshot(PostedMask);
    finish();
}
