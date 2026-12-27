#include "../mwempty/api.h"

void start(void) {
    initialize();
    posted();
    enq(Second, 62);
    note(GetMessageW(&message, 0, First, First));
    note(message.id);
    note((U)message.wp);
    snapshot(PostedMask);
    poll(0);
    poll(Available);
    peek(1);
    snapshot(PostedMask);
    finish();
}
