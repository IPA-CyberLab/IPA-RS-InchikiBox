#include "../apcqueue/api.h"
void start(void) {
    H h[2] = {mark(1), mark(0)};
    for (U i = 0; i < 4; i++) {
        CHECK(SetEvent(h[0]), 20);
        CHECK(i & 2 ? SetEvent(h[1]) : ResetEvent(h[1]), 21);
        same(10 + i);
        note(WaitForMultipleObjectsEx(2, h, i & 1, 0, 1));
        note(WaitForSingleObject(h[0], 0));
        note(WaitForSingleObject(h[1], 0));
        note(SleepEx(0, 1));
    }
    same(20);
    SetLastError(0x4567);
    note(WaitForMultipleObjectsEx(0, h, 0, 0, 1));
    note(GetLastError());
    note(SleepEx(0, 1));
    drop(h[1]);
    drop(h[0]);
    finish();
}
