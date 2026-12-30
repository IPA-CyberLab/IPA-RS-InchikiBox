// One-shot timers and private events only. Record relationships and
// callback effects rather than imposing a Windows timer granularity.
#include "api.h"
static H timer, ready, release, entered;
static U phase, caller;
static volatile U calls, returned;
static CALLBACK void invoke(H instance, H arg, H object) {
    CHECK(instance && arg == &phase && object == timer && GetCurrentThreadId() != caller, 41);
    SetEventWhenCallbackReturns(instance, ready);
    calls++;
    if (phase == 4) {
        CHECK(SetEvent(entered), 45);
        DisassociateCurrentThreadFromCallback(instance);
        CHECK(!WaitForSingleObject(release, 3000), 42);
    }
    returned++;
}
static void one(const Q *due, U index) {
    phase = index;
    SetThreadpoolTimer(timer, due, 0, 0);
    note(WaitForSingleObject(ready, 3000));
    WaitForThreadpoolTimerCallbacks(timer, 0);
    note(calls);
    note(returned);
    note(!!IsThreadpoolTimerSet(timer));
    SetThreadpoolTimer(timer, 0, 0, 0);
    note(!!IsThreadpoolTimerSet(timer));
}
void start(void) {
    caller = GetCurrentThreadId();
    ready = mark(0);
    release = mark(0);
    entered = mark(0);
    timer = CreateThreadpoolTimer(invoke, &phase, 0);
    CHECK(timer, 40);
    note(!!IsThreadpoolTimerSet(timer));
    note(!!SetThreadpoolTimerEx(timer, &later, 0, 0));
    note(!!IsThreadpoolTimerSet(timer));
    note(!!SetThreadpoolTimerEx(timer, &later, 1000, 1));
    WaitForThreadpoolTimerCallbacks(timer, 1);
    note(!!IsThreadpoolTimerSet(timer));
    note(!!SetThreadpoolTimerEx(timer, 0, 0, 0));
    note(!!IsThreadpoolTimerSet(timer));
    note(!!SetThreadpoolTimerEx(timer, 0, 0, 0));
    note(calls);
    one(&soon, 1);
    one(&immediate, 2);
    Q now;
    GetSystemTimeAsFileTime(&now);
    now += 150000;
    one(&now, 3);
    phase = 4;
    SetThreadpoolTimer(timer, &soon, 0, 0);
    // Wait for dispatch before detaching from the callback. An armed
    // but not yet expired timer has no outstanding callbacks to join.
    CHECK(!WaitForSingleObject(entered, 3000) && calls == 4, 43);
    WaitForThreadpoolTimerCallbacks(timer, 0);
    note(returned);
    note(WaitForSingleObject(ready, 0));
    SetThreadpoolTimer(timer, 0, 0, 0);
    CloseThreadpoolTimer(timer);
    CHECK(SetEvent(release), 44);
    note(WaitForSingleObject(ready, 3000));
    note(returned);
    drop(entered);
    drop(release);
    drop(ready);
    finish();
}
