#include "../mwempty/api.h"

void start(void) {
    initialize();
    PostQuitMessage(77);
    posted();
    peek(0);
    peek(1);
    peek(1);
    peek(1);
    snapshot(PostedMask);
    finish();
}
