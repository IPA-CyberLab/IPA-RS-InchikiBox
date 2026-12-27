#include "../mwempty/api.h"

void start(void) {
    initialize();
    posted();
    enq(Second, 91);
    peek(1);
    snapshot(PostedMask);
    poll(0);
    poll(Available);
    peek(1);
    snapshot(PostedMask);
    poll(0);
    finish();
}
