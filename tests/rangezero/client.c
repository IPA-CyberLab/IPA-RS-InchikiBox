// A zero-length request at the start, middle or end of a held interval.
#include "../bytelock/file.h"
static void probe(H a, H b, D pos) {
    Io x = {.offset = pos, .status = 77, .done = 88}, y = {.offset = 2};
    result(LockFileEx(a, 3, 0, 0, 0, &x));
    note((D)x.status);
    note((D)x.done);
    result(LockFileEx(b, 3, 0, 4, 0, &y));
    result(UnlockFileEx(b, 0, 4, 0, &y));
    transfer(b, 2, 4, 0);
    result(UnlockFileEx(a, 0, 0, 0, &x));
    result(UnlockFileEx(a, 0, 0, 0, &x));
    result(LockFileEx(b, 3, 0, 4, 0, &y));
    result(LockFileEx(a, 3, 0, 0, 0, &x));
    result(UnlockFileEx(a, 0, 0, 0, &x));
    result(UnlockFileEx(b, 0, 4, 0, &y));
}
void start(void) {
    H a = create(), b = fresh(0xc0000000, 3);
    for (D i = 1; i <= 6; i++)
        probe(a, b, i);
    CHECK(CloseHandle(b) && CloseHandle(a) && DeleteFileW(path), 7);
    finish();
}
