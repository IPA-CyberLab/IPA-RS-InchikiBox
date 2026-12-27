#include "../aqopen/api.h"
void start(void) {
    start_pair(0);
    get.event = ev();
    CHECK(SetEvent(get.event), 70);
    get.offset = 57;
    pending(&get, data, 7);
    note(WaitForSingleObject(get.event, 0));
    observe(&get);
    transmit("abc", 3);
    ready(&get);
    sent();
    drop(get.event);
    close_pair();
}
