// Private test of the runtime's two worker limit and wait scheduling.
// No assumption is made about the number of workers on native Windows.
#include "../pooltimer/api.h"
API Q GetTickCount64(void);
typedef struct {
    H entered, release, done;
    U worker;
} Gate;
static Gate gates[2];
static H active, discard, pulse, call_ready, end_call;
static volatile U state, ticks;
static U main_id;
static void tag(char c) {
    U n;
    CHECK(WriteFile(GetStdHandle(-11), &c, 1, &n, 0) && n == 1, 75);
}
static CALLBACK void hold(H instance, H context) {
    Gate *g = context;
    CHECK(instance && g && !g->worker, 20);
    g->worker = GetCurrentThreadId();
    SetEventWhenCallbackReturns(instance, g->done);
    CHECK(SetEvent(g->entered), 21);
    CHECK(!WaitForSingleObject(g->release, 4000), 22);
}
static CALLBACK void fire(H instance, H context, H timer) {
    CHECK(instance && timer != discard && GetCurrentThreadId() != main_id, 24);
    if (timer == active) {
        CHECK(context == &active, 25);
        if (!state) {
            state = 1;
            return;
        }
        CHECK(state == 2 && GetCurrentThreadId() == gates[0].worker, 26);
        SetEventWhenCallbackReturns(instance, call_ready);
        state = 3;
    } else {
        CHECK(timer == pulse && context == &pulse && state == 3, 27);
        ticks++;
        if (ticks == 3) {
            SetThreadpoolTimer(timer, 0, 0, 0);
            SetEventWhenCallbackReturns(instance, end_call);
        }
    }
}
void start(void) {
    main_id = GetCurrentThreadId();
    active = CreateThreadpoolTimer(fire, &active, 0);
    discard = CreateThreadpoolTimer(fire, &discard, 0);
    pulse = CreateThreadpoolTimer(fire, &pulse, 0);
    CHECK(active && discard && pulse, 30);
    Q short_time = 0ull - 20000;
    SetThreadpoolTimer(active, &short_time, 0, 0);
    // No Sleep or blocking API. The first callback still has to start
    // before the foreground thread reaches its one-second safety bound.
    Q start = GetTickCount64();
    while (!state && GetTickCount64() - start < 1000) {
    }
    CHECK(state == 1 && IsThreadpoolTimerSet(active), 31);
    WaitForThreadpoolTimerCallbacks(active, 0);
    tag('B');
    for (U i = 0; i < 2; i++) {
        Gate *g = gates + i;
        g->entered = mark(0);
        g->release = mark(0);
        g->done = mark(0);
        CHECK(TrySubmitThreadpoolCallback(hold, g, 0), 32);
        CHECK(!WaitForSingleObject(g->entered, 3000), 33);
    }
    CHECK(gates[0].worker != gates[1].worker, 34);
    call_ready = mark(0);
    end_call = mark(0);
    state = 2;
    SetThreadpoolTimer(discard, &immediate, 0, 0);
    SetThreadpoolTimer(active, &immediate, 0, 0);
    SetThreadpoolTimer(discard, 0, 0, 0);
    SetThreadpoolTimer(active, 0, 0, 0);
    CHECK(!IsThreadpoolTimerSet(active) && !IsThreadpoolTimerSet(discard), 35);
    WaitForThreadpoolTimerCallbacks(discard, 1);
    CloseThreadpoolTimer(discard);
    // Closing without cancellation retains the already queued callback.
    CloseThreadpoolTimer(active);
    CHECK(state == 2 && SetEvent(gates[0].release), 36);
    CHECK(!WaitForSingleObject(call_ready, 3000) && state == 3, 37);
    tag('C');
    SetThreadpoolTimer(pulse, &soon, 40, 0);
    H both[2] = {end_call, mark(1)};
    CHECK(!WaitForMultipleObjectsEx(2, both, 1, 3000, 0), 38);
    CHECK(!IsThreadpoolTimerSet(pulse), 39);
    WaitForThreadpoolTimerCallbacks(pulse, 1);
    CHECK(ticks == 3 && WaitForSingleObject(both[1], 0) == 258, 40);
    CloseThreadpoolTimer(pulse);
    CHECK(SetEvent(gates[1].release), 41);
    tag('P');
    drop(both[1]);
    drop(call_ready);
    drop(end_call);
    for (U i = 0; i < 2; i++) {
        CHECK(!WaitForSingleObject(gates[i].done, 3000), 42);
        drop(gates[i].done);
        drop(gates[i].release);
        drop(gates[i].entered);
    }
    ExitProcess(0);
}
