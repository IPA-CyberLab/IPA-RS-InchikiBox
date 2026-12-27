#include "../mwempty/api.h"
void start(void) {
    initialize();
    single_event(1);
    posted();
    check_wait(1, 0, PostBit, All);
    check_wait(1, 0, PostBit, All);
    peek(0);
    check_wait(0, 0, PostBit, All);
    CHECK(SetEvent(handles[0]), 87);
    check_wait(1, 0, PostBit, All);
    event_state();
    check_wait(1, 0, PostBit, All);
    peek(1);
    drop(handles[0]);
    finish();
}
