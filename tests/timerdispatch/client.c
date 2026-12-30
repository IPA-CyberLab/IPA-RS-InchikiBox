// Only unnamed timers and threads created in this process. The same PE
// and the same sequence of observations are used on the reference OS.
#include "../apcqueue/api.h"
typedef void (*Alarm)(H, U, U);
API H CreateWaitableTimerW(H, int, const unsigned short *);
API int SetWaitableTimer(H, const Q *, int, Alarm, H, int);
API int SetWaitableTimerEx(H, const Q *, int, Alarm, H, H, U);
API int CancelWaitableTimer(H);
API void GetSystemTimeAsFileTime(Q *);
static const Q soon = 0ull - 100000, future = 0ull - 600000000, past = 1;
static Q epoch;
static U issuer, phase;
static volatile U calls;
static H manual, automatic, idle;
static __attribute__((aligned(16))) void completion(H cookie, U low, U high) {
    Q stamp = ((Q)high << 32) | low, now;
    GetSystemTimeAsFileTime(&now);
    note(cookie == &phase);
    note(GetCurrentThreadId() == issuer);
    note(stamp && stamp + 10000000 >= epoch && stamp <= now + 10000000);
    note(phase);
    calls++;
    if (phase == 3)
        CHECK(CancelWaitableTimer(automatic), 50);
}
static U other(H param) {
    if (!param) {
        // A timer without a completion routine outlives its setting thread.
        CHECK(SetWaitableTimer(automatic, &soon, 0, 0, 0, 0), 51);
        return 9;
    }
    issuer = GetCurrentThreadId();
    CHECK(SetWaitableTimer(manual, &soon, 0, completion, &phase, 0), 52);
    note(WaitForSingleObjectEx(idle, 3000, 1));
    note(WaitForSingleObject(manual, 0));
    CHECK(SetWaitableTimer(manual, &past, 0, completion, &phase, 0), 53);
    note(WaitForSingleObject(manual, 3000));
    return 7;
}
void start(void) {
    manual = CreateWaitableTimerW(0, 1, 0);
    automatic = CreateWaitableTimerW(0, 0, 0);
    idle = mark(0);
    CHECK(manual && automatic, 30);
    issuer = GetCurrentThreadId();
    GetSystemTimeAsFileTime(&epoch);
    phase = 1;
    CHECK(SetWaitableTimer(manual, &soon, 0, completion, &phase, 0), 31);
    note(WaitForSingleObject(manual, 3000));
    note(SleepEx(0, 0));
    note(calls);
    note(SleepEx(3000, 1));
    note(calls);
    note(SleepEx(0, 1));
    note(WaitForSingleObject(manual, 0));
    phase = 2;
    CHECK(SetWaitableTimerEx(automatic, &soon, 0, completion, &phase, 0, 0), 32);
    note(SleepEx(3000, 1));
    note(WaitForSingleObject(automatic, 0));
    note(WaitForSingleObject(automatic, 0));
    // A callback does not consume the object signal. Multiple periods
    // before an alertable wait still leave just one callback outstanding.
    phase = 3;
    CHECK(SetWaitableTimer(automatic, &soon, 20, completion, &phase, 0), 33);
    note(WaitForSingleObject(automatic, 3000));
    note(WaitForSingleObject(automatic, 3000));
    note(SleepEx(3000, 1));
    note(calls);
    note(SleepEx(0, 1));
    phase = 4;
    CHECK(SetWaitableTimer(manual, &past, 0, completion, &phase, 0), 34);
    note(WaitForSingleObject(manual, 3000));
    CHECK(CancelWaitableTimer(manual), 35);
    note(WaitForSingleObject(manual, 0));
    note(SleepEx(0, 1));
    CHECK(SetWaitableTimer(manual, &past, 0, completion, &phase, 0), 36);
    note(WaitForSingleObject(manual, 3000));
    CHECK(SetWaitableTimer(manual, &future, 0, 0, 0, 0), 37);
    note(WaitForSingleObject(manual, 0));
    note(SleepEx(0, 1));
    CHECK(CancelWaitableTimer(manual), 38);
    phase = 5;
    H worker = CreateThread(0, 0, other, idle, 0, 0);
    CHECK(worker, 39);
    joined(worker);
    drop(worker);
    note(WaitForSingleObject(manual, 0));
    note(SleepEx(0, 1));
    note(calls);
    worker = CreateThread(0, 0, other, 0, 0, 0);
    CHECK(worker, 40);
    joined(worker);
    drop(worker);
    note(WaitForSingleObject(automatic, 3000));
    drop(manual);
    drop(automatic);
    drop(idle);
    finish();
}
