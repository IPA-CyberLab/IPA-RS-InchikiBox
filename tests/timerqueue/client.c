// Private queue timers only. Explicit events keep the callback running
// while a timer or its containing queue is pending asynchronous deletion.
#include "api.h"
static H entered, release, finished, complete;
static U caller;
static volatile U calls, fired, hold, returned;
static CALLBACK void tick(H context, unsigned char expiry) {
    CHECK(context == &entered && GetCurrentThreadId() != caller, 22);
    calls++;
    fired = expiry;
    if (hold) {
        CHECK(SetEvent(entered), 23);
        CHECK(!WaitForSingleObject(release, 5000), 24);
    }
    returned++;
    CHECK(SetEvent(finished), 25);
}
static H schedule(H q, U delay, U period, U flags) {
    H t = 0;
    CHECK(CreateTimerQueueTimer(&t, q, tick, &entered, delay, period, flags) && t, 26);
    return t;
}
static void observe(void) {
    CHECK(!WaitForSingleObject(finished, 5000), 27);
    note(calls);
    note(fired);
    note(returned);
    note(WaitForSingleObject(finished, 0));
}
static void pending(H q, int all) {
    hold = 1;
    H timer = schedule(q, 0, 0, 0);
    CHECK(!WaitForSingleObject(entered, 5000), 28);
    int ok = all ? DeleteTimerQueueEx(q, complete) : DeleteTimerQueueTimer(q, timer, complete);
    U status = ok ? 0 : GetLastError();
    note(status);
    CHECK(!status || status == 997, 29);
    note(WaitForSingleObject(complete, 0));
    note(returned);
    CHECK(SetEvent(release), 30);
    observe();
    note(WaitForSingleObject(complete, 5000));
    note(WaitForSingleObject(complete, 0));
    hold = 0;
}
void start(void) {
    caller = GetCurrentThreadId();
    entered = mark(0);
    release = mark(0);
    finished = mark(0);
    complete = mark(0);
    H q = CreateTimerQueue(), other = CreateTimerQueue();
    CHECK(q && other && q != other, 31);
    H far = schedule(other, 60000, 0, 0);
    H t = schedule(0, 1, 0, Once);
    observe();
    note(!!DeleteTimerQueueTimer(0, t, JOIN));
    t = schedule(q, 60000, 60000, 0);
    note(!!ChangeTimerQueueTimer(q, t, 1, 0));
    observe();
    note(!!DeleteTimerQueueTimer(q, t, JOIN));
    t = schedule(q, 60000, 0, 0);
    note(!!DeleteTimerQueueTimer(q, t, complete));
    note(WaitForSingleObject(complete, 5000));
    note(WaitForSingleObject(complete, 0));
    pending(q, 0);
    schedule(q, 60000, 0, 0);
    pending(q, 1);
    note(!!ChangeTimerQueueTimer(other, far, 1, 0));
    observe();
    note(!!DeleteTimerQueueEx(other, JOIN));
    H last = CreateTimerQueue();
    CHECK(last, 32);
    schedule(last, 60000, 0, 0);
    note(!!DeleteTimerQueue(last));
    note(WaitForSingleObject(finished, 0));
    drop(entered);
    drop(release);
    drop(finished);
    drop(complete);
    finish();
}
