// Only private events, one semaphore and one waitable timer. Callbacks
// pass their observations to the main thread through a completion event.
#include "api.h"
static H wait, done, signal;
static U caller;
static volatile U status, calls;
static CALLBACK void receive(H instance, H context, H object, U result) {
    CHECK(instance && context == &signal && object == wait && GetCurrentThreadId() != caller, 30);
    CHECK(result == 0 || result == 258, 31);
    status = result;
    calls++;
    SetEventWhenCallbackReturns(instance, done);
}
static void record_result(void) {
    CHECK(!WaitForSingleObject(done, 3000), 32);
    WaitForThreadpoolWaitCallbacks(wait, 0);
    note(calls);
    note(status);
}
void start(void) {
    caller = GetCurrentThreadId();
    done = mark(0);
    signal = mark(0);
    wait = CreateThreadpoolWait(receive, &signal, 0);
    CHECK(wait, 20);
    note(!!SetThreadpoolWaitEx(wait, signal, &later, 0));
    note(!!SetThreadpoolWaitEx(wait, signal, 0, 0));
    note(!!SetThreadpoolWaitEx(wait, 0, 0, 0));
    note(!!SetThreadpoolWaitEx(wait, 0, 0, 0));
    CHECK(SetEvent(signal), 21);
    note(WaitForSingleObject(signal, 0));
    SetThreadpoolWait(wait, signal, 0);
    CHECK(SetEvent(signal), 22);
    record_result();
    note(WaitForSingleObject(signal, 0));
    // A second signal needs a new registration.
    CHECK(SetEvent(signal), 23);
    note(WaitForSingleObject(done, 0));
    SetThreadpoolWait(wait, signal, 0);
    record_result();
    note(WaitForSingleObject(signal, 0));
    SetThreadpoolWait(wait, signal, &soon);
    record_result();
    SetThreadpoolWait(wait, signal, &immediate);
    record_result();
    H manual = CreateEventW(0, 1, 1, 0);
    H count = CreateSemaphoreW(0, 2, 3, 0);
    H clock = CreateWaitableTimerW(0, 0, 0);
    CHECK(manual && count && clock, 24);
    SetThreadpoolWait(wait, manual, 0);
    record_result();
    note(WaitForSingleObject(manual, 0));
    SetThreadpoolWait(wait, count, 0);
    record_result();
    note(WaitForSingleObject(count, 0));
    note(WaitForSingleObject(count, 0));
    SetThreadpoolWait(wait, clock, &later);
    CHECK(SetWaitableTimer(clock, &soon, 0, 0, 0, 0), 25);
    record_result();
    note(WaitForSingleObject(clock, 0));
    SetThreadpoolWait(wait, 0, 0);
    WaitForThreadpoolWaitCallbacks(wait, 1);
    CloseThreadpoolWait(wait);
    drop(manual);
    drop(count);
    drop(clock);
    drop(done);
    drop(signal);
    finish();
}
