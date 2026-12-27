#include "../mwempty/api.h"

void start(void) {
    initialize();
    single_event(1);
    check_wait(1, 0, PostBit, 8);
    event_state();
    CHECK(SetEvent(handles[0]), 94);
    posted();
    check_wait(1, 0, PostBit, 8);
    peek(0);
    check_wait(1, 0, PostBit, 8);
    check_wait(1, 0, PostBit, 12);
    event_state();
    peek(1);
    drop(handles[0]);
    finish();
}
