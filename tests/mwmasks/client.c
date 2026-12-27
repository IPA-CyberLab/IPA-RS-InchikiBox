#include "../mwempty/api.h"

void start(void) {
    initialize();
    posted();
    snapshot(AllPost);
    snapshot(AllPost);
    snapshot(PostBit);
    snapshot(PostedMask);
    peek(1);
    snapshot(PostedMask);
    finish();
}
