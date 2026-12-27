#include "../mwempty/api.h"

void start(void) {
    initialize();
    posted();
    inspect_queue(Second, Second, 0);
    poll(0);
    check_wait(0, 0, AllPost, 0);
    snapshot(PostedMask);
    inspect_queue(First, First, 1);
    snapshot(PostedMask);
    finish();
}
