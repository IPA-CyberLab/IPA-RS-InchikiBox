#include "../mwempty/api.h"

void start(void) {
    initialize();
    single_event(0);
    posted();
    H t = helper(handles[0]);
    check_wait(1, 1400, Keys, 0);
    snapshot(PostedMask);
    peek(1);
    end_helper(t);
    drop(handles[0]);
    finish();
}
