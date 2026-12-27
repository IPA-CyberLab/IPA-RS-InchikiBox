#include "../mwempty/api.h"

void start(void) {
    initialize();
    posted();
    PostQuitMessage(55);
    inspect_queue(Second, Second, 1);
    snapshot(PostedMask);
    peek(1);
    peek(1);
    peek(1);
    snapshot(PostedMask);
    finish();
}
