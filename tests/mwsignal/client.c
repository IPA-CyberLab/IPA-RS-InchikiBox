#include "../mwempty/api.h"

void start(void) {
    initialize();
    single_event(0);
    H t = helper(handles[0]);
    check_wait(1, 1400, PostBit, 0);
    event_state();
    snapshot(PostedMask);
    end_helper(t);
    drop(handles[0]);
    finish();
}
