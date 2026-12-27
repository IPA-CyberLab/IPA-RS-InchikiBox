#include "../apcqueue/api.h"
void start(void) {
    Q zero = 0, delay = 0ull - 10000;
    H h[2] = {mark(1), mark(0)};
    same(31);
    note(NtDelayExecution(0, &zero));
    note(NtDelayExecution(1, &zero));
    same(32);
    note(NtWaitForSingleObject(h[0], 1, &delay));
    note(WaitForSingleObject(h[0], 0));
    note(SleepEx(0, 1));
    for (U i = 0; i < 2; i++) {
        CHECK(SetEvent(h[0]), 20);
        same(40 + i);
        note(NtWaitForMultipleObjects(2, h, i, 1, &zero));
        note(WaitForSingleObject(h[0], 0));
        note(SleepEx(0, 1));
    }
    same(50);
    note(NtWaitForSingleObject(h[1], 0, &delay));
    note(NtWaitForSingleObject(h[1], 1, &delay));
    note(NtDelayExecution(1, &delay));
    drop(h[0]);
    drop(h[1]);
    finish();
}
