#include "../mwempty/api.h"

void start(void) {
    initialize();
    posted();
    inspect_queue(First, First, 1);
    snapshot(PostedMask);
    poll(Available);
    peek(0);
    snapshot(PostedMask);
    finish();
}
