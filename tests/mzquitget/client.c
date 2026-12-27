#include "../mwempty/api.h"
void start(void) {
    initialize();
    PostQuitMessage(63);
    enq(First, 28);
    note(GetMessageW(&message, 0, First, First));
    note(message.id);
    note((U)message.wp);
    peek(1);
    peek(1);
    finish();
}
