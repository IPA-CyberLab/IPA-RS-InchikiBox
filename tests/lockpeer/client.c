#include "../lockowner/protocol.h"
typedef struct {
    Q status, count, offset;
    H event;
} Io;
API int LockFileEx(H, D, D, D, D, Io *);
API int UnlockFile(H, D, D, D, D);
void start(void) {
    events();
    wait_for(a);
    H f = CreateFileW(path, 0xc0000000, 7, 0, 3, 0x80, 0);
    CHECK(f != (H)-1, 20);
    reject(f, 0, 0);
    reject(f, 2, 1);
    CHECK(!UnlockFile(f, 0, 0, 4, 0) && GetLastError() == 158, 21);
    Io range = {.offset = 4};
    CHECK(LockFileEx(f, 1, 0, 4, 0, &range), 22);
    reject(f, 4, 1);
    CHECK(SetEvent(b), 23);
    wait_for(a);
    H next = CreateFileW(moved, 0x80000000, 7, 0, 3, 0x80, 0);
    CHECK(next != (H)-1, 24);
    reject(next, 0, 0);
    CHECK(CloseHandle(f) && SetEvent(b), 25);
    wait_for(a);
    D packet[2], n;
    CHECK(ReadFile(next, packet, 8, &n, 0) && n == 8 && packet[0] == packet[1], 26);
    CHECK(WriteFile(GetStdHandle(-11), packet, 4, &n, 0) && n == 4, 27);
    CHECK(CloseHandle(next) && SetEvent(b), 28);
    finish_pair();
}
