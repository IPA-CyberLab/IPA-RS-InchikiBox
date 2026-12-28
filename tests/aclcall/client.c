#include "api.h"
static H kept;
static void initial(void) {
    const W *cmd = GetCommandLineW();
    unsigned n = 0;
    while (cmd[n])
        ++n;
    if (n >= 7 && cmd[n - 7] == ' ' && cmd[n - 6] == 'r' && cmd[n - 5] == 'e' &&
        cmd[n - 4] == 's' && cmd[n - 3] == 'u' && cmd[n - 2] == 'm' && cmd[n - 1] == 'e') {
        inspect(FILED, 1);
        inspect(FILEC, 0);
        change_acl(FILED, 0);
        inspect(FILED, 0);
        CHECK(DeleteFileW(FILED) && DeleteFileW(FILEC), 42);
        ExitProcess(0);
    }
    H f = CreateFileW(FILEA, 0x40000000, 7, 0, 1, 128, 0);
    CHECK(f != (H)-1 && CloseHandle(f), 43);
    kept = CreateFileW(FILEB, 0xc0000000, 7, 0, 1, 128, 0);
    D wrote = 0;
    CHECK(kept != (H)-1 && WriteFile(kept, "Q", 1, &wrote, 0) && wrote == 1, 44);
}
static void verify(D i) {
    if (!i) {
        inspect(FILEB, 1);
        D wrote = 0;
        CHECK(WriteFile(kept, "R", 1, &wrote, 0) && wrote == 1, 45);
        CHECK(CloseHandle(kept) && DeleteFileW(FILEA), 46);
        inspect(FILEB, 1);
    } else if (i == 1) {
        inspect(FILEB, 0);
        CHECK(CopyFileW(FILEB, FILEC, 1) && MoveFileExW(FILEB, FILED, 0), 47);
        inspect(FILEC, 0);
        inspect(FILED, 0);
    } else {
        inspect(FILED, 1);
        inspect(FILEC, 0);
    }
}
#include "../usercall/drive.h"
