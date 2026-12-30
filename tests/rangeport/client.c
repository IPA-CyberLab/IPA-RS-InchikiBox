// A pending acquisition, a cancellation and a tagged manual-reset event.
// In all three cases the lock belongs to a different open than its owner.
#include "../rangeevents/events.h"
API H CreateIoCompletionPort(H, H, Q, D);
API int GetQueuedCompletionStatus(H, D *, Q *, Io **, D);
static const Q Key = 0x2211334455667788ull;
static void attempt(H a, H b, H port, D kind) {
    Io owner = {.offset = 2};
    CHECK(LockFileEx(a, 3, 0, 4, 0, &owner), 6);
    H event = kind == 2 ? CreateEventW(0, 1, 0, 0) : 0;
    CHECK(kind != 2 || event, 7);
    Io lock = {.done = 99, .offset = 3, .event = (H)((Q)event | (kind == 2))};
    result(LockFileEx(b, 2, 0, 2, 0, &lock));
    note((D)lock.status);
    D n = 88;
    Q key = 0;
    Io *got = 0;
    result(GetQueuedCompletionStatus(port, &n, &key, &got, 0));
    note(got == 0);
    if (kind == 1)
        result(CancelIoEx(b, &lock));
    CHECK(UnlockFileEx(a, 0, 4, 0, &owner), 8);
    if (event)
        note(WaitForSingleObject(event, 2000));
    n = 77;
    got = 0;
    key = 0;
    result(GetQueuedCompletionStatus(port, &n, &key, &got, event ? 0 : 2000));
    note(got == &lock);
    note(key == Key);
    note(got ? n : 0);
    note((D)lock.status);
    note((D)lock.done);
    transfer(a, 3, 2, 0);
    result(UnlockFileEx(b, 0, 2, 0, &lock));
    transfer(a, 3, 2, 0);
    result(GetQueuedCompletionStatus(port, &n, &key, &got, 0));
    note(!got);
    if (event)
        CHECK(CloseHandle(event), 9);
}
void start(void) {
    H a = create(), b = async_file();
    H port = CreateIoCompletionPort(b, 0, Key, 1);
    CHECK(port, 10);
    for (D kind = 0; kind < 3; kind++)
        attempt(a, b, port, kind);
    CHECK(CloseHandle(b) && CloseHandle(port) && CloseHandle(a) && DeleteFileW(path), 11);
    finish();
}
