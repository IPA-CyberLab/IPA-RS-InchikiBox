// Private session geometry and quota checks. Never run on a real volume.
#include "../fsspace/volume.h"
static void remaining(U used) {
    Q avail = 0, total = 0, free = 0;
    CHECK(GetDiskFreeSpaceExW(root, &avail, &total, &free), 30);
    CHECK(avail == free && total == 65536 && free == total - used, 31);
    U spc, bpc, units, capacity;
    CHECK(GetDiskFreeSpaceW(root, &spc, &bpc, &units, &capacity), 32);
    CHECK(spc * bpc == 4096 && (Q)capacity * 4096 == total && units == free / 4096, 33);
    CHECK(!NtQueryVolumeInformationFile(file, &io, &data, 32, 7), 34);
    CHECK(data.q[0] == capacity && data.q[1] == units && data.q[2] == units, 35);
}
void start(void) {
    mounted();
    remaining(0);
    U n = 0;
    CHECK(WriteFile(file, "hello", 5, &n, 0) && n == 5, 36);
    remaining(5);
    CHECK(SetFilePointerEx(file, 5001, 0, 0) && SetEndOfFile(file), 37);
    remaining(5001);
    CHECK(SetFilePointerEx(file, 65536, 0, 0) && SetEndOfFile(file), 38);
    remaining(65536);
    CHECK(!WriteFile(file, "x", 1, &n, 0) && GetLastError() == 112, 39);
    remaining(65536);
    CHECK(SetFilePointerEx(file, 0, 0, 0) && SetEndOfFile(file), 40);
    remaining(0);
    CHECK(CloseHandle(file) && DeleteFileW(path), 41);
    ExitProcess(0);
}
