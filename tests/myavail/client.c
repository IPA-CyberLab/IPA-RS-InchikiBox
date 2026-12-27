#include "../mwempty/api.h"

void start(void) {
    initialize();
    single_event(1);
    posted();
    peek(0);
    check_wait(1, 0, PostBit, Available);
    check_wait(1, 0, PostBit, 0);
    check_wait(1, 0, PostBit, Available);
    event_state();
    peek(1);
    drop(handles[0]);
    finish();
}
