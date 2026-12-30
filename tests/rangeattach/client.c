// Observe each file independently before binding, after setting
// notification modes and after a complete lock/unlock cycle.
#include "../rangeevents/events.h"
API H CreateIoCompletionPort(H, H, Q, D);
API int SetFileCompletionNotificationModes(H, Byte);
static void attempt(H f, H e, D mode, int set_first) {
    note(WaitForSingleObject(f, 0));
    if (set_first) {
        result(SetFileCompletionNotificationModes(f, (Byte)mode));
        note(WaitForSingleObject(f, 0));
    }
    H port = CreateIoCompletionPort(f, 0, 17, 1);
    CHECK(port, 6);
    note(WaitForSingleObject(f, 0));
    if (!set_first) {
        result(SetFileCompletionNotificationModes(f, (Byte)mode));
        note(WaitForSingleObject(f, 0));
    }
    Io io = {.offset = 3, .event = (H)((Q)e | 1)};
    CHECK(ResetEvent(e), 7);
    result(LockFileEx(f, 3, 0, 1, 0, &io));
    note(WaitForSingleObject(f, 0));
    note(WaitForSingleObject(e, 0));
    result(UnlockFileEx(f, 0, 1, 0, &io));
    note(WaitForSingleObject(f, 0));
    note(WaitForSingleObject(e, 0));
    CHECK(CloseHandle(f) && CloseHandle(port), 8);
}
void start(void) {
    H a = create(), b = fresh(0xc0000000, 3), e = CreateEventW(0, 1, 0, 0);
    CHECK(e, 9);
    note(WaitForSingleObject(a, 0));
    note(WaitForSingleObject(b, 0));
    transfer(b, 1, 1, 0);
    note(WaitForSingleObject(b, 0));
    for (D mode = 0; mode < 4; mode++) {
        attempt(async_file(), e, mode, 0);
        attempt(async_file(), e, mode, 1);
    }
    CHECK(CloseHandle(e) && CloseHandle(b) && CloseHandle(a) && DeleteFileW(path), 10);
    finish();
}
