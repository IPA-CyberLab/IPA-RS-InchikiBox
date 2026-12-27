#include "../aqopen/api.h"
static U cancel_other(H p) {
    CHECK(p == &get, 70);
    outcome(CancelIo(file));
    note(WaitForSingleObject(get.event, 0));
    outcome(CancelIoEx(file, &get));
    return 71;
}
void start(void) {
    start_pair(0);
    get.event = ev();
    pending(&get, data, 4);
    H t = CreateThread(0, 0, cancel_other, &get, 0, 0);
    CHECK(t, 72);
    joined(t);
    drop(t);
    ready(&get);
    drop(get.event);
    close_pair();
}
