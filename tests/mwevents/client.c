#include "../mwempty/api.h"

void start(void) {
    initialize();
    single_event(1);
    handles[1] = mark(1);
    posted();
    for (U i = 0; i < 4; i++)
        check_wait(2, 0, PostBit, 0);
    event_state();
    note(WaitForSingleObject(handles[1], 0));
    peek(1);
    drop(handles[1]);
    drop(handles[0]);
    finish();
}
