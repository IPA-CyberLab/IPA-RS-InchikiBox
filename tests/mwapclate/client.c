#include "../mwempty/api.h"
static U listen_for_apc(H ready) {
    initialize();
    CHECK(SetEvent(ready), 87);
    check_wait(1, 1500, PostBit, Alertable);
    note(SleepEx(0, 1));
    event_state();
    return 67;
}
void start(void) {
    single_event(0);
    H ready = mark(0);
    H thread = CreateThread(0, 0, listen_for_apc, ready, 0, 0);
    CHECK(thread && !WaitForSingleObject(ready, 1300), 85);
    SleepEx(20, 0);
    queue(thread, record, 88);
    end_helper(thread);
    drop(ready);
    drop(handles[0]);
    finish();
}
