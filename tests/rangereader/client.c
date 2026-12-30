#include "../lockowner/protocol.h"
typedef struct {
    Q status, count, offset;
    H event;
} Io;
API int LockFileEx(H, D, D, D, D, Io *);
API int GetOverlappedResult(H, Io *, D *, int);
void start(void) {
    events();
    wait_for(a);
    H f = CreateFileW(path, 0xc0000000, 7, 0, 3, 0x40000080, 0);
    Io r = {.event = CreateEventW(0, 1, 1, 0)};
    CHECK(f != (H)-1 && r.event, 20);
    CHECK(!LockFileEx(f, 2, 0, 4, 0, &r) && GetLastError() == 997, 21);
    CHECK(WaitForSingleObject(r.event, 0) == 258 && SetEvent(b), 22);
    wait_for(r.event);
    D n = 99;
    CHECK(GetOverlappedResult(f, &r, &n, 0) && !n && !r.status && !r.count, 23);
    H alias = CreateFileW(moved, 0xc0000000, 7, 0, 3, 0x80, 0);
    CHECK(alias != (H)-1, 24);
    reject(alias, 0, 0);
    CHECK(SetEvent(b), 25);
    wait_for(a);
    // No explicit unlock. The last handle for this open must suffice.
    CHECK(CloseHandle(f) && CloseHandle(r.event) && SetEvent(b), 26);
    wait_for(a);
    D seen;
    CHECK(ReadFile(alias, &seen, 4, &n, 0) && n == 4, 27);
    CHECK(WriteFile(GetStdHandle(-11), &seen, 4, &n, 0) && n == 4, 28);
    CHECK(CloseHandle(alias) && SetEvent(b), 29);
    finish_pair();
}
