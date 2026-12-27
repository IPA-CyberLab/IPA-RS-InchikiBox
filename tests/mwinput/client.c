#include "../mwempty/api.h"

void start(void) {
    initialize();
    CHECK(PostMessageW(0, 256, 'A', 1), 88);
    note(GetInputState());
    check_wait(0, 0, Keys, 0);
    snapshot(PostedMask | Keys);
    peek(1);
    note(GetInputState());
    snapshot(PostedMask | Keys);
    finish();
}
