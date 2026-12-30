// Retrieve a batch containing a conflicting and an independent lock.
// The completion key and OVERLAPPED addresses are checked in this PE.
#include "../rangeevents/events.h"
typedef struct {
    Q key;
    Io *overlapped;
    Q status;
    D count, pad;
} Entry;
_Static_assert(sizeof(Entry) == 32, "Win64 OVERLAPPED_ENTRY");
API H CreateIoCompletionPort(H, H, Q, D);
API int GetQueuedCompletionStatusEx(H, Entry *, D, D *, D, int);
static void attempt(H a, H e, D mode) {
    H b = async_file(), port = CreateIoCompletionPort(b, 0, 42, 1);
    CHECK(port && ResetEvent(e), 6);
    Io x = {.offset = 1}, y = {.offset = 2}, z = {.offset = 7};
    if (mode & 1)
        y.event = (H)((Q)e | !!(mode & 2));
    if (mode & 2)
        z.event = e;
    CHECK(LockFileEx(a, 3, 0, 3, 0, &x), 7);
    result(LockFileEx(b, 3, 0, 2, 0, &y));
    note((D)y.status);
    note(WaitForSingleObject(b, 0));
    note(WaitForSingleObject(e, 0));
    result(LockFileEx(b, 3, 0, 1, 0, &z));
    note((D)z.status);
    note(WaitForSingleObject(b, 0));
    note(WaitForSingleObject(e, 0));
    Entry entries[2] = {{0}};
    D n = 0;
    result(GetQueuedCompletionStatusEx(port, entries, 2, &n, 0, 0));
    note(n);
    for (D i = 0; i < 2; i++) {
        Entry *p = entries + i;
        note(p->key == 42);
        note(p->overlapped == &y ? 1 : p->overlapped == &z ? 2 : 0);
        note((D)p->status);
        note(p->count);
    }
    transfer(a, 7, 1, 0);
    CHECK(UnlockFileEx(b, 0, 1, 0, &z) && UnlockFileEx(a, 0, 3, 0, &x), 8);
    CHECK(CloseHandle(b) && CloseHandle(port), 9);
}
void start(void) {
    H a = create(), e = CreateEventW(0, 1, 0, 0);
    CHECK(e, 10);
    for (D i = 0; i < 4; i++)
        attempt(a, e, i);
    CHECK(CloseHandle(e) && CloseHandle(a) && DeleteFileW(path), 11);
    finish();
}
