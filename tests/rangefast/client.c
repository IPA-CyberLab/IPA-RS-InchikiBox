// Sample a reopened file before and after inline locks, notification
// mode changes, an ordinary transfer and a second lock. No port is bound.
#include "../rangeevents/events.h"
API int SetFileCompletionNotificationModes(H, Byte);
static void sample(H f, D mode) {
    Io lock = {.offset = 2};
    note(WaitForSingleObject(f, 0));
    result(LockFileEx(f, 3, 0, 2, 0, &lock));
    note(WaitForSingleObject(f, 0));
    result(SetFileCompletionNotificationModes(f, (Byte)mode));
    note(WaitForSingleObject(f, 0));
    result(UnlockFileEx(f, 0, 2, 0, &lock));
    note(WaitForSingleObject(f, 0));
    D written = 0;
    Io out = {.offset = 2};
    int ok = WriteFile(f, "A", 1, &written, &out);
    if (!ok && GetLastError() == 997)
        ok = GetOverlappedResult(f, &out, &written, 1);
    CHECK(ok && written == 1, 6);
    note(WaitForSingleObject(f, 0));
    result(LockFileEx(f, 3, 0, 2, 0, &lock));
    note(WaitForSingleObject(f, 0));
    CHECK(UnlockFileEx(f, 0, 2, 0, &lock), 7);
    note(WaitForSingleObject(f, 0));
    CHECK(CloseHandle(f), 8);
}
void start(void) {
    H a = create();
    for (D mode = 0; mode < 4; mode++) {
        sample(fresh(0xc0000000, 3), mode);
        sample(async_file(), mode);
    }
    transfer(a, 2, 1, 0);
    CHECK(CloseHandle(a) && DeleteFileW(path), 9);
    finish();
}
