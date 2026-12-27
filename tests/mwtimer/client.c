#include "../mwempty/api.h"

void start(void) {
    initialize();
    Q id = SetTimer(0, 0, 15, 0);
    CHECK(id, 85);
    check_wait(0, 1300, Timer, 0);
    snapshot(Timer | PostedMask);
    int found = PeekMessageW(&message, 0, 0x113, 0x113, 1);
    note(found);
    note(message.id);
    note(message.wp == id);
    note(message.lp == 0);
    CHECK(KillTimer(0, id), 86);
    finish();
}
