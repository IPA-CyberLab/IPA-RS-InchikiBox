#include "../mwempty/api.h"

void start(void) {
    initialize();
    single_event(1);
    check_wait(1, 3, PostBit, All);
    event_state();
    CHECK(SetEvent(handles[0]), 87);
    posted();
    peek(0);
    check_wait(1, 0, PostBit, All);
    event_state();
    peek(1);
    drop(handles[0]);
    finish();
}
