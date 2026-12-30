// Exercise the immediate path only. Observe ownership and the release
// order of a shared lock placed over an exclusive lock.
#include "../bytelock/file.h"
static void change(H f, D flags, D first, D n) {
    Io io = {.offset = first};
    result(flags ? LockFileEx(f, flags, 0, n, 0, &io) : UnlockFileEx(f, 0, n, 0, &io));
    note((D)io.status);
    note((D)io.done);
    CHECK(io.offset == first && !io.event, 5);
}
void start(void) {
    H f = create(), other = fresh(0xc0000000, 3);
    change(f, 1, 2, 4);
    change(other, 1, 4, 3);
    transfer(f, 3, 2, 0);
    transfer(f, 2, 1, 1);
    transfer(other, 3, 3, 1);
    change(f, 3, 2, 4);
    change(other, 3, 4, 3);
    change(other, 0, 4, 3);
    change(f, 0, 2, 4);
    transfer(other, 3, 1, 1);
    change(f, 3, 3, 4);
    change(f, 1, 3, 4);
    change(other, 1, 3, 4);
    transfer(f, 4, 1, 0);
    transfer(other, 4, 1, 0);
    transfer(f, 4, 1, 1);
    change(f, 0, 3, 4);
    transfer(other, 4, 1, 0);
    transfer(f, 4, 1, 1);
    change(f, 0, 3, 4);
    transfer(other, 4, 1, 1);
    change(f, 0, 3, 4);
    change(f, 1, 3, 2);
    change(f, 1, 3, 2);
    change(f, 0, 3, 2);
    transfer(f, 3, 1, 1);
    change(f, 0, 3, 2);
    CHECK(CloseHandle(f) && CloseHandle(other) && DeleteFileW(path), 6);
    finish();
}
