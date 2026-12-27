#include "../mwempty/api.h"
void start(void) {
    initialize();
    PostQuitMessage(101);
    inspect_queue(Second, Second, 1);
    snapshot(PostedMask);
    peek(1);
    snapshot(PostedMask);
    finish();
}
