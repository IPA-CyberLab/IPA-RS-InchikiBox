// A duplicate shares a file object. An independent open does not.
#include "file.h"
API H GetCurrentProcess(void);
API int DuplicateHandle(H, H, H, H *, D, int, D);
void start(void) {
    H f = create(), other = fresh(0xc0000000, 3), copy = 0;
    H p = GetCurrentProcess();
    CHECK(DuplicateHandle(p, f, p, &copy, 0, 0, 2), 5);
    result(LockFile(f, 3, 0, 3, 0));
    transfer(f, 2, 5, 0);
    transfer(copy, 2, 5, 0);
    transfer(other, 0, 3, 0);
    transfer(other, 6, 4, 0);
    transfer(other, 2, 2, 0);
    transfer(other, 4, 3, 1);
    transfer(copy, 4, 1, 1);
    result(LockFile(f, 3, 0, 3, 0));
    result(LockFile(copy, 4, 0, 1, 0));
    result(LockFile(other, 2, 0, 2, 0));
    result(LockFile(other, 6, 0, 1, 0));
    result(UnlockFile(other, 3, 0, 3, 0));
    result(UnlockFile(other, 6, 0, 1, 0));
    result(UnlockFile(f, 3, 0, 2, 0));
    result(UnlockFile(copy, 3, 0, 3, 0));
    transfer(other, 2, 5, 0);
    result(UnlockFile(f, 3, 0, 3, 0));
    result(LockFile(f, 20, 0, 2, 0));
    result(LockFile(other, 21, 0, 4, 0));
    result(UnlockFile(f, 20, 0, 2, 0));
    result(LockFile(f, 0xfffffffeu, 0, 8, 0));
    result(LockFile(other, 2, 1, 2, 0));
    result(LockFile(other, 2, 0, 2, 0));
    result(UnlockFile(other, 2, 0, 2, 0));
    result(UnlockFile(f, 0xfffffffeu, 0, 8, 0));
    result(LockFile(f, 0, 0, 2, 0));
    result(LockFile(f, 2, 0, 2, 0));
    result(UnlockFile(f, 0, 0, 4, 0));
    result(CloseHandle(f));
    transfer(other, 0, 1, 0);
    result(CloseHandle(copy));
    transfer(other, 0, 10, 0);
    result(CloseHandle(other));
    CHECK(DeleteFileW(path), 6);
    finish();
}
