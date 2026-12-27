#include "../mwempty/api.h"
void start(void) {
    initialize();
    PostQuitMessage(44);
    note(GetMessageW(&message, 0, 0, 0));
    note(message.id);
    note((U)message.wp);
    snapshot(PostedMask);
    poll(Available);
    peek(1);
    snapshot(PostedMask);
    finish();
}
