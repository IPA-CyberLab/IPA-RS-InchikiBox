// The default worker and queue quotas below are local runtime limits.
// Exercise cancellation without assuming a Windows pool will saturate.
#include "../poolwork/api.h"
typedef struct {
    H work, arrived, release;
    volatile U id, calls;
} Gate;
static Gate gates[2];
static H keep, selected, ready, done;
static volatile U order, serial;
static CALLBACK void hold(H instance, H value, H work) {
    Gate *g = value;
    CHECK(g && g->work == work && instance && !g->calls, 30);
    g->calls++;
    g->id = GetCurrentThreadId();
    CHECK(SetEvent(g->arrived), 31);
    CHECK(!WaitForSingleObject(g->release, 3000), 32);
}
static CALLBACK void job(H instance, H value, H work) {
    CHECK(instance && value == &ready && GetCurrentThreadId() == gates[0].id, 33);
    if (work == keep) {
        CHECK(order == 0, 34);
        order = 1;
    } else {
        CHECK(work == selected && order == 2, 35);
        order = 3;
    }
}
static CALLBACK void simple(H instance, H value) {
    CHECK(instance && value == done && order == 1 && GetCurrentThreadId() == gates[0].id, 36);
    order = 2;
}
static CALLBACK U legacy(H value) {
    CHECK(value == done && order == 3 && GetCurrentThreadId() == gates[0].id, 37);
    order = 4;
    CHECK(SetEvent(done), 38);
    return 17;
}
static CALLBACK U waiter(H value) {
    CHECK(SetEvent(ready), 39);
    WaitForThreadpoolWorkCallbacks(value, 1);
    serial++;
    return 94;
}
static void tag(char c) {
    U n;
    CHECK(WriteFile(GetStdHandle(-11), &c, 1, &n, 0) && n == 1, 75);
}
void start(void) {
    ready = mark(0);
    done = mark(0);
    CHECK(!QueueUserWorkItem(legacy, done, 0x100) && GetLastError() == 50, 41);
    CHECK(!CreateThreadpoolWork(job, 0, &ready) && GetLastError() == 50, 42);
    for (U i = 0; i < 2; i++) {
        Gate *g = gates + i;
        g->arrived = mark(0);
        g->release = mark(0);
        g->work = CreateThreadpoolWork(hold, g, 0);
        CHECK(g->work, 43);
        SubmitThreadpoolWork(g->work);
        CHECK(!WaitForSingleObject(g->arrived, 3000), 44);
    }
    CHECK(gates[0].id != gates[1].id, 45);
    tag('P');
    keep = CreateThreadpoolWork(job, &ready, 0);
    selected = CreateThreadpoolWork(job, &ready, 0);
    CHECK(keep && selected && keep != selected, 46);
    for (U i = 0; i < 31; i++)
        SubmitThreadpoolWork(selected);
    SubmitThreadpoolWork(keep);
    CloseThreadpoolWork(keep);
    CHECK(TrySubmitThreadpoolCallback(simple, done, 0), 47);
    for (U i = 0; i < 31; i++)
        SubmitThreadpoolWork(selected);
    CHECK(!TrySubmitThreadpoolCallback(simple, done, 0) && GetLastError() == 8, 48);
    CHECK(!QueueUserWorkItem(legacy, done, 0) && GetLastError() == 8, 49);
    WaitForThreadpoolWorkCallbacks(selected, 1);
    CHECK(!order, 50);
    tag('C');
    SubmitThreadpoolWork(selected);
    CHECK(QueueUserWorkItem(legacy, done, 0x10), 51);
    // A queued entry for the same work is removed, but its active
    // callback must finish before the waiting thread can return.
    SubmitThreadpoolWork(gates[1].work);
    H t = CreateThread(0, 0, waiter, gates[1].work, 0, 0);
    CHECK(t && !WaitForSingleObject(ready, 3000), 52);
    CHECK(WaitForSingleObject(t, 10) == 258 && !serial, 53);
    CHECK(SetEvent(gates[0].release), 54);
    CHECK(!WaitForSingleObject(done, 3000) && order == 4 && !serial, 55);
    WaitForThreadpoolWorkCallbacks(selected, 0);
    CloseThreadpoolWork(selected);
    tag('Q');
    CHECK(SetEvent(gates[1].release), 56);
    CHECK(!WaitForSingleObject(t, 3000) && serial == 1, 57);
    U code = 0;
    CHECK(GetExitCodeThread(t, &code) && code == 94, 58);
    drop(t);
    for (U i = 0; i < 2; i++) {
        Gate *g = gates + i;
        WaitForThreadpoolWorkCallbacks(g->work, 0);
        CHECK(g->calls == 1, 59);
        CloseThreadpoolWork(g->work);
        drop(g->release);
        drop(g->arrived);
    }
    // All work records must be reclaimable after the last callback.
    H list[16];
    for (U i = 0; i < 16; i++) {
        list[i] = CreateThreadpoolWork(job, 0, 0);
        CHECK(list[i], 60);
    }
    CHECK(!CreateThreadpoolWork(job, 0, 0) && GetLastError() == 8, 61);
    for (U i = 0; i < 16; i++)
        CloseThreadpoolWork(list[i]);
    drop(done);
    drop(ready);
    tag('F');
    ExitProcess(0);
}
