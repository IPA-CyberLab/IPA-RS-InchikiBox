#include "../mwempty/api.h"
void start(void) {
    initialize();
    enq(18, 42);
    enq(First, 27);
    note(GetMessageW(&message, 0, First, First));
    note(message.id);
    note((U)message.wp);
    peek(1);
    peek(1);
    finish();
}
