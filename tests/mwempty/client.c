#include "../mwempty/api.h"

void start(void) {
    initialize();
    snapshot(PostedMask);
    note(GetInputState());
    poll(0);
    poll(Available);
    check_wait(0, 0, 0, 0);
    legacy(0, 0, 0, PostBit);
    check_wait(0, 2, PostBit, 0);
    peek(1);
    finish();
}
