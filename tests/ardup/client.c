#include "../aqopen/api.h"

void start(void) {
    start_pair(0);
    H copy, me = GetCurrentProcess();
    CHECK(DuplicateHandle(me, file, me, &copy, 0, 0, 2), 71);
    get.event = ev();
    pending(&get, data, 6);
    outcome(CancelIoEx(copy, &get));
    note(WaitForSingleObject(get.event, 250));
    observe(&get);
    outcome(CancelIoEx(file, &get));
    drop(copy);
    drop(get.event);
    close_pair();
}
