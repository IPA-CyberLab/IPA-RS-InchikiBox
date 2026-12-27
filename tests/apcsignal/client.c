#include "../apcqueue/api.h"
static H signal;
static void observe(Q n) {
    note((U)n);
    note(WaitForSingleObject(signal, 0));
}
void start(void) {
    signal = mark(0);
    H h = mark(0);
    for (U i = 0; i < 4; i++) {
        CHECK(i & 1 ? SetEvent(h) : ResetEvent(h), 20);
        queue(GetCurrentThread(), observe, i + 10);
        note(SignalObjectAndWait(signal, h, i >> 1, 1));
        note(WaitForSingleObject(signal, 0));
        note(WaitForSingleObject(h, 0));
        note(SleepEx(0, 1));
    }
    same(50);
    SetLastError(0x3333);
    note(SignalObjectAndWait(signal, 0, 0, 1));
    note(GetLastError());
    note(WaitForSingleObject(signal, 0));
    note(SleepEx(0, 1));
    drop(signal);
    drop(h);
    finish();
}
