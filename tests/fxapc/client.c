#include "../fxadd/api.h"
void start(void) {
    open_watch();
    CHECK(extended(file, sizeof bytes, Files, 0, 2, complete_ex), 93);
    add(A);
    expected = identity(A);
    note(calls);
    note(SleepEx(1500, 1));
    note(calls);
    note(WaitForSingleObject(get.event, 0));
    erase(A);
    close_watch();
}
