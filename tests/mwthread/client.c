#include "../mwempty/api.h"

void start(void) {
    initialize();
    H t = helper(0);
    check_wait(0, 1300, PostBit, 0);
    snapshot(PostedMask);
    peek(1);
    end_helper(t);
    finish();
}
