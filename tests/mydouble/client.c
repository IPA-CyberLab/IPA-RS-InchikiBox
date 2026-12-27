#include "../mwempty/api.h"

void start(void) {
    initialize();
    PostQuitMessage(23);
    PostQuitMessage(45);
    peek(0);
    peek(1);
    peek(1);
    peek(1);
    snapshot(PostedMask);
    finish();
}
