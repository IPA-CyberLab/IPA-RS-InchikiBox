// ReadFile and WriteFile on synchronous handles, with either the current
// position or a separate OVERLAPPED offset and optional event.
#include "../rangeevents/events.h"
static void sample(H f, H e, unsigned flags, int write) {
    CHECK(SetFilePointerEx(f, flags ? 9 : 2, 0, 0), 6);
    CHECK(flags == 3 ? SetEvent(e) : ResetEvent(e), 7);
    Io io = {.status = 55, .done = 66, .offset = 2, .event = flags >= 2 ? e : 0};
    D data = 0x51525354, n = 77;
    Io *p = flags ? &io : 0;
    int ok = write ? WriteFile(f, &data, 2, &n, p) : ReadFile(f, &data, 2, &n, p);
    result(ok);
    note(n);
    note((D)io.status);
    note((D)io.done);
    note(data);
    note(WaitForSingleObject(f, 0));
    note(WaitForSingleObject(e, 0));
    Q pos = 0;
    CHECK(SetFilePointerEx(f, 0, &pos, 1), 8);
    note((D)pos);
    note(WaitForSingleObject(f, 0));
}
void start(void) {
    H a = create(), b = fresh(0xc0000000, 3), e = CreateEventW(0, 1, 0, 0);
    CHECK(e && LockFile(a, 2, 0, 4, 0), 9);
    for (unsigned i = 0; i < 4; i++) {
        sample(b, e, i, 0);
        sample(b, e, i, 1);
    }
    CHECK(UnlockFile(a, 2, 0, 4, 0), 10);
    sample(b, e, 2, 0);
    sample(b, e, 2, 1);
    transfer(a, 2, 1, 0);
    CHECK(CloseHandle(a) && CloseHandle(b) && CloseHandle(e) && DeleteFileW(path), 11);
    finish();
}
