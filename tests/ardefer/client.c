#include "../aqopen/api.h"

void start(void) {
    start_pair(0);
    get.event = ev();
    CHECK(SetEvent(get.event), 65);
    get.bytes = 0x7654;
    pending(&get, data, 6);
    note(WaitForSingleObject(get.event, 0));
    outcome(CancelIo(file));
    ready(&get);
    drop(get.event);
    close_pair();
}
