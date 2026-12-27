#include "../mwempty/api.h"

void start(void) {
    initialize();
    H t = helper(0);
    note(WaitMessage());
    snapshot(PostedMask);
    peek(1);
    end_helper(t);
    finish();
}
