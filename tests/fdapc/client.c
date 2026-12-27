#include "../fdadd/api.h"
void start(void) {
    open_watch();
    CHECK(watch(file, bytes, sizeof bytes, Files, 0, &get, complete_watch), 74);
    add(B);
    note(calls);
    note(SleepEx(1500, 1));
    note(calls);
    note(WaitForSingleObject(get.event, 0));
    erase(B);
    close_watch();
}
