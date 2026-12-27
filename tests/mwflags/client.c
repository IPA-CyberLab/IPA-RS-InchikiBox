#include "../mwempty/api.h"

void start(void) {
    initialize();
    posted();
    snapshot(PostBit);
    snapshot(PostBit);
    snapshot(AllPost);
    snapshot(PostedMask);
    peek(1);
    snapshot(PostedMask);
    finish();
}
