// Observe the signaling and status block on successful and failed
// immediate operations, including the unlock path with an event.
#include "events.h"
static void check(H f, H e, D flags) {
    Io io = {.status = 77, .done = 88, .offset = 1, .event = e};
    CHECK(ResetEvent(e), 6);
    result(flags ? LockFileEx(f, flags, 0, 3, 0, &io) : UnlockFileEx(f, 0, 3, 0, &io));
    note((D)io.status);
    note((D)io.done);
    note(WaitForSingleObject(e, 0));
    note(WaitForSingleObject(f, 0));
    CHECK(io.event == e && io.offset == 1, 7);
}
static void try_pair(H a, H b, H e, H observer) {
    check(a, e, 3);
    check(b, e, 3);
    check(b, e, 0);
    transfer(b, 2, 1, 0);
    check(a, e, 0);
    check(b, e, 1);
    transfer(observer, 2, 1, 1);
    check(b, e, 0);
}
void start(void) {
    H a = create(), b = fresh(0xc0000000, 3), c = async_file();
    H e = CreateEventW(0, 1, 0, 0);
    CHECK(e, 8);
    try_pair(a, b, e, a);
    try_pair(c, b, e, a);
    CHECK(CloseHandle(e) && CloseHandle(c) && CloseHandle(b) && CloseHandle(a) && DeleteFileW(path),
          9);
    finish();
}
