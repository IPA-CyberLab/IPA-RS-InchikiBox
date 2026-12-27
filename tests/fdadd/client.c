#include "api.h"
void start(void) {
    open_watch();
    get.bytes = 0x4556;
    get.offset = 41;
    get.upper = 52;
    CHECK(SetEvent(get.event), 71);
    listen_for(Files, 0);
    report(&get);
    note(WaitForSingleObject(get.event, 0));
    observe(&get);
    add(A);
    inspect_changes();
    erase(A);
    close_watch();
}
