#include "../mwempty/api.h"

void start(void) {
    initialize();
    posted();
    poll(0);
    poll(0);
    poll(Available);
    snapshot(PostedMask);
    snapshot(PostedMask);
    peek(1);
    snapshot(PostedMask);
    poll(0);
    finish();
}
