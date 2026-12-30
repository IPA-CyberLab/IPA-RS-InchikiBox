// The named timer is shared with tests/alarmedit. That PE resets or
// cancels the timer through its own handle, never through the callback.
#include "../alarmcall/api.h"
API D SleepEx(D, int);
API D QueueUserAPC(void (*)(Q), H, Q);
API H GetCurrentThread(void);
static H timer;
static const Q due = 1;
static volatile D seen;
static __attribute__((aligned(16))) void stale(H data, D lo, D hi) {
    (void)data;
    (void)lo;
    (void)hi;
    ExitProcess(35);
}
static void ordered(Q n) {
    CHECK(n == seen, 36);
    seen++;
}
static void stage(void) {
    CHECK(QueueUserAPC(ordered, GetCurrentThread(), seen), 32);
    CHECK(SetWaitableTimer(timer, &due, 0, stale, 0, 0), 33);
    CHECK(!WaitForSingleObject(timer, 3000), 34);
    CHECK(!SleepEx(1, 0), 37);
    CHECK(QueueUserAPC(ordered, GetCurrentThread(), seen + 1), 38);
}
static void initial(void) {
    timer = CreateWaitableTimerW(0, 1, TIMER);
    CHECK(timer, 30);
    // Exercise circular queue wrap before removing its middle entry.
    for (D i = 0; i < 63; i++)
        CHECK(QueueUserAPC(ordered, GetCurrentThread(), i), 39);
    CHECK(SleepEx(0, 1) == 192 && seen == 63, 40);
    stage();
}
static void verify(D step) {
    if (!step)
        CHECK(!WaitForSingleObject(timer, 3000), 41);
    else
        CHECK(WaitForSingleObject(timer, 0) == 258, 42);
    CHECK(SleepEx(0, 1) == 192 && seen == 65 + step * 2 && !SleepEx(0, 1), 43);
    mark("RCL"[step]);
    if (step < 2)
        stage();
    else
        CHECK(CancelWaitableTimer(timer), 44); // Keep the name alive for the final access check.
}
#include "../usercall/drive.h"
