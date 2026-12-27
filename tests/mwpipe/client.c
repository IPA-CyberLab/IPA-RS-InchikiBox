#include "../mwempty/api.h"
static U send_reply(H p) {
    CHECK(!p, 85);
    SleepEx(20, 0);
    transmit("reply", 4);
    return 31;
}
void start(void) {
    initialize();
    start_pair(0);
    get.event = ev();
    handles[0] = get.event;
    pending(&get, data, 4);
    H t = CreateThread(0, 0, send_reply, 0, 0, 0);
    CHECK(t, 82);
    check_wait(1, 1300, PostBit, 0);
    observe(&get);
    sent();
    end_helper(t);
    drop(get.event);
    drop(file);
    drop(peer);
    finish();
}
