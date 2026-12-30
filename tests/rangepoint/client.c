// Compare two point locks at the same offset, then a crossing range.
#include "../bytelock/file.h"
static void attempt(H a, H second, H observer, D first_mode, D second_mode) {
    Io x = {.offset = 3}, y = {.offset = 3}, z = {.offset = 2};
    result(LockFileEx(a, first_mode, 0, 0, 0, &x));
    result(LockFileEx(second, second_mode, 0, 0, 0, &y));
    transfer(observer, 2, 2, 0);
    result(UnlockFileEx(second, 0, 0, 0, &y));
    result(LockFileEx(observer, 1, 0, 2, 0, &z));
    result(UnlockFileEx(observer, 0, 2, 0, &z));
    result(UnlockFileEx(a, 0, 0, 0, &x));
    result(UnlockFileEx(a, 0, 0, 0, &x));
}
void start(void) {
    H a = create(), b = fresh(0xc0000000, 3), c = fresh(0xc0000000, 3);
    for (D i = 0; i < 8; i++)
        attempt(a, i & 4 ? a : b, c, 1 | (i & 2), 1 | ((i & 1) << 1));
    CHECK(CloseHandle(c) && CloseHandle(b) && CloseHandle(a) && DeleteFileW(path), 6);
    finish();
}
