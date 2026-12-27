#include "../mwempty/api.h"
void start(void) {
    initialize();
    enq(18, 31);
    enq(Second, 32);
    inspect_queue(Second, Second, 1);
    peek(1);
    peek(1);
    finish();
}
