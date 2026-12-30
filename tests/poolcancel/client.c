// The timeout is much longer than the entire probe. Examine each wait call's
// effect on an armed registration before any callback has been queued.
#include "../poolwait/api.h"
static CALLBACK void on_timer(H instance, H arg, H timer) {
    (void)instance;
    (void)arg;
    (void)timer;
    ExitProcess(30);
}
static CALLBACK void on_signal(H instance, H arg, H wait, U status) {
    (void)instance;
    (void)arg;
    (void)wait;
    (void)status;
    ExitProcess(31);
}
void start(void) {
    H event = mark(0);
    H timer = CreateThreadpoolTimer(on_timer, 0, 0);
    H wait = CreateThreadpoolWait(on_signal, 0, 0);
    CHECK(timer && wait, 20);
    for (U cancel = 0; cancel < 2; cancel++) {
        for (U period = 0; period < 2; period++) {
            SetThreadpoolTimer(timer, &later, period * 1000, 0);
            note(!!IsThreadpoolTimerSet(timer));
            WaitForThreadpoolTimerCallbacks(timer, cancel);
            note(!!IsThreadpoolTimerSet(timer));
            note(!!SetThreadpoolTimerEx(timer, 0, 0, 0));
            note(!!IsThreadpoolTimerSet(timer));
        }
        SetThreadpoolWait(wait, event, 0);
        WaitForThreadpoolWaitCallbacks(wait, cancel);
        note(!!SetThreadpoolWaitEx(wait, 0, 0, 0));
        SetThreadpoolWait(wait, event, &later);
        WaitForThreadpoolWaitCallbacks(wait, cancel);
        note(!!SetThreadpoolWaitEx(wait, 0, 0, 0));
    }
    CloseThreadpoolTimer(timer);
    CloseThreadpoolWait(wait);
    drop(event);
    finish();
}
