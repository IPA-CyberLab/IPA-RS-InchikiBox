#include "../mwempty/api.h"

void start(void) {
    initialize();
    posted();
    legacy(0, 0, 0, PostBit);
    legacy(0, 0, 0, PostBit);
    peek(0);
    legacy(0, 0, 0, PostBit);
    enq(Second, 4);
    legacy(0, 0, 0, PostBit);
    peek(1);
    peek(1);
    finish();
}
