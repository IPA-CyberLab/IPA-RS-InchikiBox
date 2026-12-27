#include "../mwempty/api.h"

void start(void) {
    initialize();
    PostQuitMessage(23);
    poll(0);
    snapshot(PostedMask);
    peek(0);
    poll(0);
    poll(Available);
    peek(1);
    snapshot(PostedMask);
    finish();
}
