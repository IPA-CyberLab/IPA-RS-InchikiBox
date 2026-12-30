// Compare file and user event signaling to actual IOCP packet delivery.
#include "../rangeevents/events.h"
API H CreateIoCompletionPort(H, H, Q, D);
API int GetQueuedCompletionStatus(H, D *, Q *, Io **, D);
API int SetFileCompletionNotificationModes(H, Byte);
static void observe(H f, H port, H event, Io *io, D action) {
    CHECK(ResetEvent(event), 6);
    result(action ? LockFileEx(f, 3, 0, 2, 0, io) : UnlockFileEx(f, 0, 2, 0, io));
    note(WaitForSingleObject(event, 0));
    note(WaitForSingleObject(f, 0));
    D n = 99;
    Q key = 0;
    Io *packet = 0;
    result(GetQueuedCompletionStatus(port, &n, &key, &packet, 0));
    note(packet == io && key == 42 && n == 0);
}
static void attempt(H a, H e, D mode) {
    H b = async_file(), port = CreateIoCompletionPort(b, 0, 42, 1);
    CHECK(port, 7);
    Io x = {.offset = 1}, y = {.offset = 1, .event = e};
    note(WaitForSingleObject(b, 0));
    result(SetFileCompletionNotificationModes(b, (Byte)mode));
    CHECK(LockFileEx(a, 3, 0, 2, 0, &x), 8);
    observe(b, port, e, &y, 1);
    CHECK(UnlockFileEx(a, 0, 2, 0, &x), 9);
    observe(b, port, e, &y, 1);
    transfer(a, 1, 2, 0);
    observe(b, port, e, &y, 0);
    CHECK(CloseHandle(b) && CloseHandle(port), 10);
}
void start(void) {
    H a = create(), e = CreateEventW(0, 1, 0, 0);
    CHECK(e, 11);
    for (D mode = 0; mode < 4; mode++)
        attempt(a, e, mode);
    CHECK(CloseHandle(e) && CloseHandle(a) && DeleteFileW(path), 12);
    finish();
}
