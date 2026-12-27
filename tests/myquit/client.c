#include "../mwempty/api.h"

void start(void) {
    initialize();
    PostQuitMessage(7);
    snapshot(PostedMask);
    peek(1);
    snapshot(PostedMask);
    poll(Available);
    snapshot(PostedMask);
    peek(0);
    snapshot(PostedMask);
    poll(Available);
    finish();
}
