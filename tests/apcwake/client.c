#include "../apcqueue/api.h"
static H ready, channel[2];
static void acknowledge(Q which) {
    note(0x10000 + (U)which);
    note(WaitForSingleObject(channel[0], 0));
}
static U wait_on_channel(H arg) {
    Q interval = 0ull - 20000000;
    U which = (U)(Q)arg;
    note(0x20000 + which);
    CHECK(SetEvent(ready), 23);
    switch (which) {
    case 0:
        return SleepEx(2000, 1);
    case 1:
        return WaitForSingleObjectEx(channel[0], 2000, 1);
    case 2:
        return WaitForMultipleObjectsEx(2, channel, 0, 2000, 1);
    case 3:
        return WaitForMultipleObjectsEx(2, channel, 1, 2000, 1);
    case 4:
        return NtDelayExecution(1, &interval);
    case 5:
        return NtWaitForSingleObject(channel[0], 1, &interval);
    default:
        return NtWaitForMultipleObjects(2, channel, 1, 1, &interval);
    }
}
void start(void) {
    ready = mark(0);
    channel[0] = mark(0);
    channel[1] = mark(0);
    for (Q i = 0; i < 7; i++) {
        H t = CreateThread(0, 0, wait_on_channel, (H)i, 0, 0);
        CHECK(t, 20);
        CHECK(WaitForSingleObject(ready, 2000) == 0, 21);
        queue(t, acknowledge, i);
        joined(t);
        drop(t);
        CHECK(SetEvent(channel[0]), 22);
        note(WaitForSingleObject(channel[0], 0));
    }
    drop(ready);
    drop(channel[0]);
    drop(channel[1]);
    finish();
}
