// Keep the owner until after all pending-state observations. Each
// operation has a fresh OVERLAPPED and the event starts signaled.
#include "../rangeevents/events.h"
static void attempt(H a, H b, H e, D how) {
    Io owner = {.offset = 1}, r = {.done = 88, .offset = 2, .event = e};
    CHECK(LockFileEx(a, 3, 0, 3, 0, &owner), 6);
    CHECK(SetEvent(e), 7);
    result(LockFileEx(b, how == 1 ? 0 : 2, 0, 1, 0, &r));
    note((D)r.status);
    note(WaitForSingleObject(e, 0));
    D n = 77;
    result(GetOverlappedResult(b, &r, &n, 0));
    note(n);
    if (how == 2) {
        result(CancelIoEx(b, &r));
        note(WaitForSingleObject(e, 2000));
    }
    CHECK(UnlockFileEx(a, 0, 3, 0, &owner), 8);
    note(WaitForSingleObject(e, 2000));
    n = 44;
    result(GetOverlappedResult(b, &r, &n, 0));
    note(n);
    note((D)r.status);
    note((D)r.done);
    transfer(a, 2, 1, 0);
    transfer(a, 2, 1, 1);
    result(UnlockFileEx(b, 0, 1, 0, &r));
    transfer(a, 2, 1, 0);
    result(CancelIoEx(b, &r));
}
void start(void) {
    H a = create(), b = async_file(), e = CreateEventW(0, 1, 0, 0);
    CHECK(e, 9);
    for (D i = 0; i < 3; i++)
        attempt(a, b, e, i);
    CHECK(CloseHandle(e) && CloseHandle(b) && CloseHandle(a) && DeleteFileW(path), 10);
    finish();
}
