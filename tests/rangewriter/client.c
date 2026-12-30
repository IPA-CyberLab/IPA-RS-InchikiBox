// Hold the first four bytes until the other process has a pending lock.
// Release the held range after rename and confirm the other open owns it.
#include "../lockowner/protocol.h"
API int LockFile(H, D, D, D, D);
API int UnlockFile(H, D, D, D, D);
API int MoveFileW(const W *, const W *);
API int DeleteFileW(const W *);
void start(void) {
    events();
    D data = 0, n;
    for (D pos = 0; pos < 4; pos += n)
        CHECK(ReadFile(GetStdHandle(-10), (Byte *)&data + pos, 4 - pos, &n, 0) && n, 10);
    H f = CreateFileW(path, 0xc0000000, 7, 0, 1, 0x80, 0);
    CHECK(f != (H)-1 && WriteFile(f, &data, 4, &n, 0) && n == 4, 11);
    CHECK(LockFile(f, 0, 0, 4, 0) && SetEvent(a), 12);
    wait_for(b);
    CHECK(MoveFileW(path, moved), 13);
    CHECK(UnlockFile(f, 0, 0, 4, 0), 14);
    wait_for(b);
    reject(f, 0, 0);
    reject(f, 0, 1);
    CHECK(SetEvent(a), 15);
    wait_for(b);
    CHECK(LockFile(f, 0, 0, 4, 0), 16);
    D seen = 0;
    CHECK(ReadFile(f, &seen, 4, &n, 0) && n == 4 && seen == data, 17);
    CHECK(CloseHandle(f) && SetEvent(a), 18);
    wait_for(b);
    CHECK(DeleteFileW(moved), 19);
    finish_pair();
}
