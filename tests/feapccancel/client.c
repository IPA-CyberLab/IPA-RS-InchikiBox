#include "../fdadd/api.h"
void start(void) {
    open_watch();
    CHECK(watch(file, bytes, sizeof bytes, Files, 0, &get, complete_watch), 94);
    outcome(CancelIoEx(file, &get));
    note(calls);
    note(SleepEx(1300, 1));
    note(calls);
    note(WaitForSingleObject(get.event, 0));
    close_watch();
}
