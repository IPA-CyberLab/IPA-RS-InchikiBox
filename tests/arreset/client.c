#include "../aqopen/api.h"

void start(void) {
    start_pair(0);
    get.event = ev();
    pending(&get, data, 5);
    outcome(DisconnectNamedPipe(file));
    note(WaitForSingleObject(get.event, 500));
    observe(&get);
    if (get.status == 259) {
        CHECK(CancelIoEx(file, &get), 68);
        CHECK(!WaitForSingleObject(get.event, 1200), 69);
    }
    sent();
    drop(get.event);
    close_pair();
}
