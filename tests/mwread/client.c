#include "../mwempty/api.h"

void start(void) {
    initialize();
    posted();
    peek(0);
    poll(0);
    poll(Available);
    snapshot(PostedMask);
    poll(Available);
    peek(1);
    poll(Available);
    snapshot(PostedMask);
    finish();
}
