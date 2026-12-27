#include "../mwempty/api.h"

void start(void) {
    initialize();
    posted();
    peek(0);
    snapshot(PostedMask);
    enq(Second, 92);
    poll(0);
    peek(1);
    poll(0);
    peek(1);
    snapshot(PostedMask);
    finish();
}
