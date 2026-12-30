// The same synchronous handle is observed through Win32 and the reported
// NT status. Querying completion must not wait for a denied write.
#include "../rangeevents/events.h"
static void inspect(H f, H e, D at, D n, int write) {
    CHECK(SetFilePointerEx(f, 6, 0, 0), 6);
    if (e)
        CHECK(ResetEvent(e), 7);
    D data = 0x51525354, done = 77;
    Io io = {.status = 55, .done = 66, .offset = at, .event = e};
    result(write ? WriteFile(f, &data, n, &done, &io) : ReadFile(f, &data, n, &done, &io));
    note(done);
    note((D)io.status);
    note((D)io.done);
    CHECK(io.offset == at && io.event == e, 8);
    done = 88;
    result(GetOverlappedResult(f, &io, &done, 0));
    note(done);
    note(WaitForSingleObject(f, 0));
    note(e ? WaitForSingleObject(e, 0) : ~0u);
    Q pos = 0;
    CHECK(SetFilePointerEx(f, 0, &pos, 1), 9);
    note((D)pos);
}
static void close_all(H a, H b, H e) {
    transfer(a, 2, 1, 0);
    CHECK(CloseHandle(a) && CloseHandle(b) && CloseHandle(e) && DeleteFileW(path), 18);
    finish();
}
