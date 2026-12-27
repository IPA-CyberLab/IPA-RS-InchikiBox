#include "../aqopen/api.h"

void start(void) {
    start_pair(0);
    get.event = ev();
    CHECK(ReadFileEx(file, data, 4, &get, completed), 60);
    outcome(CancelIoEx(file, &get));
    drain(1);
    note(WaitForSingleObject(get.event, 0));
    observe(&get);
    drop(get.event);
    close_pair();
}
