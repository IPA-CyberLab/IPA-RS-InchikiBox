#include "../mwempty/api.h"

void start(void) {
    initialize();
    PostQuitMessage(-5);
    peek(1);
    poll(0);
    poll(Available);
    check_wait(0, 0, AllPost, Available);
    snapshot(PostedMask);
    peek(0);
    snapshot(PostedMask);
    posted();
    poll(0);
    peek(1);
    snapshot(PostedMask);
    finish();
}
