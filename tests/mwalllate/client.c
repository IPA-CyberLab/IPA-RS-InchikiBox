#include "../mwempty/api.h"

void start(void) {
    initialize();
    single_event(1);
    H t = helper(0);
    legacy(1, 1, 1400, PostBit);
    event_state();
    peek(1);
    end_helper(t);
    drop(handles[0]);
    finish();
}
