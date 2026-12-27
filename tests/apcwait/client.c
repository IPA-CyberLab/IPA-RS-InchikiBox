#include "../apcqueue/api.h"
void start(void) {
    H h = mark(0);
    for (U state = 0; state <= 1; state++)
        for (U ms = 0; ms <= 1; ms++) {
            CHECK(state ? SetEvent(h) : ResetEvent(h), 20);
            same(10 + 2 * state + ms);
            note(WaitForSingleObjectEx(h, ms, 1));
            note(WaitForSingleObject(h, 0));
            note(SleepEx(0, 1));
        }
    same(20);
    CHECK(SetEvent(h), 21);
    note(WaitForSingleObjectEx(h, 0, 0));
    note(WaitForSingleObjectEx(h, 0, 1));
    same(21);
    SetLastError(0x3456);
    note(WaitForSingleObjectEx(0, 1, 1));
    note(GetLastError());
    note(SleepEx(0, 1));
    drop(h);
    finish();
}
