#include "protocol.h"
API int LockFile(H, D, D, D, D);
API int UnlockFile(H, D, D, D, D);
API int MoveFileW(const W *, const W *);
API int DeleteFileW(const W *);
void start(void) {
    events();
    D packet[2] = {0, 0x11111111}, n;
    for (D pos = 0; pos < 4; pos += n)
        CHECK(ReadFile(GetStdHandle(-10), (Byte *)packet + pos, 4 - pos, &n, 0) && n, 10);
    H f = CreateFileW(path, 0xc0000000, 7, 0, 1, 0x80, 0);
    CHECK(f != (H)-1 && WriteFile(f, packet, 8, &n, 0) && n == 8, 11);
    CHECK(LockFile(f, 0, 0, 4, 0) && SetEvent(a), 12);
    wait_for(b);
    reject(f, 4, 1);
    D same = 0;
    CHECK(ReadFile(f, &same, 4, &n, 0) && n == 4 && same == packet[1], 13);
    CHECK(MoveFileW(path, moved) && SetEvent(a), 14);
    wait_for(b);
    CHECK(SetFilePointerEx(f, 4, 0, 0), 15);
    CHECK(WriteFile(f, packet, 4, &n, 0) && n == 4, 16);
    CHECK(UnlockFile(f, 0, 0, 4, 0) && SetEvent(a), 17);
    wait_for(b);
    CHECK(CloseHandle(f) && DeleteFileW(moved), 18);
    finish_pair();
}
