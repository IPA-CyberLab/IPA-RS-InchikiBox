#include "../mwempty/api.h"

void start(void) {
    initialize();
    single_event(1);
    posted();
    check_wait(1, 0, PostBit, All);
    check_wait(1, 0, PostBit, All);
    event_state();
    peek(0);
    CHECK(SetEvent(handles[0]), 95);
    check_wait(1, 0, PostBit, All);
    check_wait(1, 0, PostBit, All | Available);
    event_state();
    peek(1);
    drop(handles[0]);
    finish();
}
