#include "../mwempty/api.h"
void start(void) {
    initialize();
    PostQuitMessage(37);
    peek(1);
    posted();
    peek(1);
    snapshot(PostedMask);
    peek(0);
    snapshot(PostedMask);
    finish();
}
