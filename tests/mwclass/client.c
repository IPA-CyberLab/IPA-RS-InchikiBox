#include "../mwempty/api.h"

void start(void) {
    initialize();
    CHECK(PostMessageW(0, 0x113, 123, 0), 88);
    snapshot(PostedMask | Timer);
    check_wait(0, 0, Timer, Available);
    peek(1);
    CHECK(PostMessageW(0, 15, 124, 0), 89);
    snapshot(PostedMask | 32);
    check_wait(0, 0, 32, Available);
    peek(1);
    CHECK(PostMessageW(0, 0x201, 1, 0), 90);
    note(GetInputState());
    snapshot(PostedMask | 7);
    peek(1);
    finish();
}
