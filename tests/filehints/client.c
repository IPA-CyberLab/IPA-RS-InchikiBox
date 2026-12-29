// Guest-only round trip. Never open a Linux path or an external share.
#include "../msipkg/output.h"
API D GetLastError(void);
API int ReadFile(Q, void *, D, D *, void *);
#define BAD (~(Q)0)
static const W path[] = L"flags.bin";
enum {
    sync = 0x100000, identify = 0x10000, sqos = 0x100000, reparse = 0x200000,
    random = 0x10000000, sequential = 0x8000000
};
void start(void) {
    if (private_profile()) {
        CreateFileW(path, 0, 0, 0, 3, 0x04000000, 0);
        ExitProcess(80);
    }
    Q file = CreateFileW(path, 0xc0000000, 0, 0, 1, 128 | sequential, 0);
    D n = 0;
    CHECK(file != BAD && WriteFile(file, "hint", 4, &n, 0) && n == 4, 1);
    Q other = CreateFileW(path, 0x80000000, 7, 0, 3, random | reparse, 0);
    CHECK(other == BAD && GetLastError() == 32 && CloseHandle(file), 2);
    CHECK(CreateFileW(path, 0xc0000000, 7, 0, 2, reparse, 0) == BAD && GetLastError() == 87, 3);
    CHECK(CreateFileW(path, 0, 7, 0, 3, identify, 0) == BAD && GetLastError() == 87, 4);
    CHECK(CreateFileW(L"\\\\.\\pipe\\local", 0xc0000000, 0, 0, 3, sqos, 0) == BAD &&
          GetLastError() == 50, 5);
    CHECK(CreateFileW(L"\\\\.\\device", 0, 0, 0, 3, reparse, 0) == BAD &&
          GetLastError() == 50, 6);
    const D options[] = {sequential, random, reparse, sqos, sqos | identify, sqos | reparse};
    for (D i = 0; i < sizeof options / sizeof *options; i++) {
        file = CreateFileW(path, sync | 0x80000000, 7, 0, 3, options[i], 0);
        D value = 0;
        CHECK(file != BAD && ReadFile(file, &value, 4, &n, 0) && n == 4 &&
              value == 0x746e6968, 10 + i);
        CHECK(!WriteFile(file, &value, 4, &n, 0) && GetLastError() == 5, 20 + i);
        CHECK(CloseHandle(file), 30 + i);
    }
    CHECK(DeleteFileW(path), 40);
    append("hints=6");
    finish(0);
}
