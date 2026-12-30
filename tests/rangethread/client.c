// A synchronous lock can wait without suspending the other guest thread.
// The worker retains its grant until the owner has tested access.
#include "../rangeevents/events.h"
API H CreateThread(H, Q, D (*)(H), H, D, D *);
static H start_call, acquired, release;
static Io lock;
static D failure;
static D worker(H f) {
    CHECK(SetEvent(start_call), 10);
    if (!LockFileEx(f, 2, 0, 3, 0, &lock))
        failure = GetLastError();
    CHECK(SetEvent(acquired) && !WaitForSingleObject(release, 5000), 11);
    if (!failure && !UnlockFileEx(f, 0, 3, 0, &lock))
        failure = GetLastError();
    return 0;
}
static void attempt(H f, H other) {
    Io owner = {.offset = 1};
    CHECK(LockFileEx(f, 3, 0, 4, 0, &owner), 12);
    H t = CreateThread(0, 0, worker, other, 0, 0);
    CHECK(t && !WaitForSingleObject(start_call, 5000), 13);
    note(WaitForSingleObject(acquired, 40));
    // A separate open remains usable while the other handle is blocked.
    H observer = fresh(0x80000000, 3);
    transfer(observer, 2, 1, 0);
    CHECK(CloseHandle(observer), 18);
    CHECK(UnlockFileEx(f, 0, 4, 0, &owner), 14);
    CHECK(!WaitForSingleObject(acquired, 5000), 15);
    note(failure);
    note((D)lock.status);
    note((D)lock.done);
    transfer(f, 0, 1, 0);
    transfer(f, 0, 1, 1);
    transfer(other, 0, 1, 0);
    CHECK(SetEvent(release) && !WaitForSingleObject(t, 5000), 16);
    note(failure);
    transfer(f, 0, 1, 0);
    CHECK(CloseHandle(t), 17);
}
void start(void) {
    H a = create(), b = fresh(0xc0000000, 3);
    start_call = CreateEventW(0, 0, 0, 0);
    acquired = CreateEventW(0, 1, 0, 0);
    release = CreateEventW(0, 0, 0, 0);
    CHECK(start_call && acquired && release, 6);
    attempt(a, b);
    CHECK(CloseHandle(release) && CloseHandle(acquired) && CloseHandle(start_call), 7);
    CHECK(CloseHandle(b) && CloseHandle(a) && DeleteFileW(path), 8);
    finish();
}
