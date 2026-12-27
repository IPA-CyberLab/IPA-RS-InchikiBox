#include "../mwempty/api.h"
void start(void) {
    initialize();
    PostQuitMessage(77);
    enq(Second, 31);
    inspect_queue(18, 18, 1);
    peek(1);
    peek(1);
    finish();
}
