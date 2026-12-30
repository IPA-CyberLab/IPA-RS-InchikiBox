// Exercise this runtime's worker budget, API subset, and registration limit.
#include "../regwait/api.h"
API int ReleaseSemaphore(H, int, int *);
static H reached, finished, gate, go, source, self, closed;
static void mark_test(unsigned char value) {
    U wrote = 0;
    CHECK(WriteFile(GetStdHandle(-11), &value, 1, &wrote, 0) && wrote == 1, 19);
}
static CALLBACK void pair(H context, unsigned char expired) {
    CHECK(!expired && context == &source, 20);
    CHECK(ReleaseSemaphore(reached, 1, 0), 21);
    CHECK(!WaitForSingleObject(gate, 3000), 22);
    CHECK(ReleaseSemaphore(finished, 1, 0), 23);
}
static U unblock(H context) {
    CHECK(context == &go && !WaitForSingleObject(go, 3000), 24);
    SleepEx(15, 0);
    CHECK(SetEvent(gate), 25);
    return 0;
}
static CALLBACK void cancel_self(H context, unsigned char expired) {
    CHECK(!expired && context == &self, 26);
    CHECK(!UnregisterWaitEx(self, closed) && GetLastError() == 997, 27);
    CHECK(WaitForSingleObject(closed, 0) == 258, 28);
    mark_test('S');
}
void start(void) {
    reached = CreateSemaphoreW(0, 0, 2, 0);
    finished = CreateSemaphoreW(0, 0, 2, 0);
    source = CreateSemaphoreW(0, 2, 2, 0);
    gate = CreateEventW(0, 1, 0, 0);
    go = mark(0);
    closed = mark(0);
    CHECK(reached && finished && source && gate, 30);
    H job;
    CHECK(RegisterWaitForSingleObject(&job, source, pair, &source, ~0u, 0), 31);
    CHECK(!WaitForSingleObject(reached, 3000) && !WaitForSingleObject(reached, 3000), 32);
    CHECK(WaitForSingleObject(source, 0) == 258, 33);
    CHECK(!UnregisterWaitEx(job, finished) && GetLastError() == 6, 34);
    H worker = CreateThread(0, 0, unblock, &go, 0, 0);
    CHECK(worker && SetEvent(go), 35);
    CHECK(UnregisterWaitEx(job, JOIN), 36);
    CHECK(!WaitForSingleObject(finished, 0) && !WaitForSingleObject(finished, 0), 37);
    CHECK(!WaitForSingleObject(worker, 3000), 38);
    drop(worker);
    mark_test('J');
    CHECK(RegisterWaitForSingleObject(&self, source, cancel_self, &self, ~0u, 0), 39);
    CHECK(ReleaseSemaphore(source, 1, 0) && !WaitForSingleObject(closed, 3000), 40);
    CHECK(ReleaseSemaphore(source, 1, 0) && !WaitForSingleObject(source, 0), 41);
    CHECK(!UnregisterWait(self) && GetLastError() == 6, 42);
    CHECK(!RegisterWaitForSingleObject(&job, source, pair, &source, ~0u, 4) && GetLastError() == 50,
          43);
    CHECK(!RegisterWaitForSingleObject(&job, source, pair, &source, ~0u, 256) &&
              GetLastError() == 50,
          44);
    H mutex = CreateMutexW(0, 0, 0);
    CHECK(mutex, 45);
    CHECK(!RegisterWaitForSingleObjectEx(mutex, pair, &source, ~0u, 0) && GetLastError() == 50, 46);
    drop(mutex);
    H jobs[16];
    for (U n = 0; n < 16; n++)
        CHECK(RegisterWaitForSingleObject(jobs + n, source, pair, &source, ~0u, Once), 47);
    CHECK(!RegisterWaitForSingleObject(&job, source, pair, &source, ~0u, Once) &&
              GetLastError() == 8,
          48);
    for (U n = 0; n < 16; n++)
        CHECK(UnregisterWait(jobs[n]), 49);
    CHECK(RegisterWaitForSingleObject(&job, source, pair, &source, ~0u, Once), 50);
    CHECK(UnregisterWaitEx(job, closed) && !WaitForSingleObject(closed, 0), 51);
    mark_test('R');
    drop(gate);
    drop(go);
    drop(closed);
    drop(reached);
    drop(finished);
    drop(source);
    ExitProcess(0);
}
