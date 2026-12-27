#include "../aqopen/api.h"
static U start_read(H p) {
    pending(p, data, 2);
    return 77;
}
void start(void) {
    start_pair(0);
    get.event = ev();
    H t = CreateThread(0, 0, start_read, &get, 0, 0);
    CHECK(t, 68);
    joined(t);
    drop(t);
    note(WaitForSingleObject(get.event, 500));
    observe(&get);
    if (get.status == 259) {
        CHECK(CancelIoEx(file, &get), 69);
        CHECK(!WaitForSingleObject(get.event, 1200), 70);
    }
    drop(get.event);
    close_pair();
}
