#include "api.h"
static H done, release, mutex, semaphore, work;
static Q critical[5];
static U caller, token;
static volatile U result, completed;
static CALLBACK U legacy(H ctx) {
    result = ctx == &token && GetCurrentThreadId() != caller;
    CHECK(SetEvent(done), 31);
    return 7;
}
static CALLBACK void simple(H instance, H ctx) {
    CHECK(instance && ctx == &token && GetCurrentThreadId() != caller, 32);
    SetEventWhenCallbackReturns(instance, done);
    result = WaitForSingleObject(done, 0);
}
static CALLBACK void job(H instance, H ctx, H object) {
    CHECK(instance && ctx == &token && object == work && GetCurrentThreadId() != caller, 33);
    completed++;
    if (completed == 25) {
        CHECK(!WaitForSingleObject(mutex, 3000), 34);
        EnterCriticalSection(critical);
        LeaveCriticalSectionWhenCallbackReturns(instance, critical);
        ReleaseSemaphoreWhenCallbackReturns(instance, semaphore, 2);
        ReleaseMutexWhenCallbackReturns(instance, mutex);
        SetEventWhenCallbackReturns(instance, done);
        CHECK(WaitForSingleObject(done, 0) == 258 && WaitForSingleObject(semaphore, 0) == 258, 35);
    } else if (completed == 26) {
        SetEventWhenCallbackReturns(instance, done);
        DisassociateCurrentThreadFromCallback(instance);
        CHECK(!WaitForSingleObject(release, 3000), 36);
        completed++;
    }
}
void start(void) {
    caller = GetCurrentThreadId();
    done = mark(0);
    release = mark(0);
    mutex = CreateMutexW(0, 0, 0);
    semaphore = CreateSemaphoreW(0, 0, 2, 0);
    InitializeCriticalSection(critical);
    CHECK(mutex && semaphore, 20);
    note(!!QueueUserWorkItem(legacy, &token, 0));
    note(WaitForSingleObject(done, 3000));
    note(result);
    note(!!TrySubmitThreadpoolCallback(simple, &token, 0));
    note(WaitForSingleObject(done, 3000));
    note(result);
    work = CreateThreadpoolWork(job, &token, 0);
    CHECK(work, 21);
    WaitForThreadpoolWorkCallbacks(work, 1);
    note(completed);
    for (U i = 0; i < 25; i++) {
        SubmitThreadpoolWork(work);
        WaitForThreadpoolWorkCallbacks(work, 0);
        CHECK(completed == i + 1, 22);
    }
    note(completed);
    note(WaitForSingleObject(done, 3000));
    note(WaitForSingleObject(mutex, 3000));
    note(!!ReleaseMutex(mutex));
    note(WaitForSingleObject(semaphore, 3000));
    note(WaitForSingleObject(semaphore, 0));
    note(WaitForSingleObject(semaphore, 0));
    CHECK(TryEnterCriticalSection(critical), 23);
    LeaveCriticalSection(critical);
    DeleteCriticalSection(critical);
    SubmitThreadpoolWork(work);
    WaitForThreadpoolWorkCallbacks(work, 0);
    note(completed);
    note(WaitForSingleObject(done, 0));
    CloseThreadpoolWork(work);
    CHECK(SetEvent(release), 24);
    note(WaitForSingleObject(done, 3000));
    note(completed);
    drop(done);
    drop(release);
    drop(mutex);
    drop(semaphore);
    finish();
}
