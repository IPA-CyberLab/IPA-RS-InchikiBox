#include "../mwempty/api.h"

void start(void) {
    initialize();
    enq(18, 5);
    posted();
    inspect_queue(Second, Second, 1);
    peek(1);
    snapshot(PostedMask);
    peek(1);
    snapshot(PostedMask);
    finish();
}
