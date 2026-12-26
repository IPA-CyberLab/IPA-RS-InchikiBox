// Capture all GetNamedPipeInfo outputs, including flags the caller may
// not recognize. Only fixed-width fields cross the observation channel.
#include "../pipes/base.h"
API H GetStdHandle(U);
static U report[16];
static const W path[] = L"\\\\.\\pipe\\InchikiBox情報2026";
static void inspect(H h, unsigned index) {
    U *p = report + index;
    CHECK(GetNamedPipeInfo(h, p, p + 1, p + 2, p + 3), 1 + index);
}
void start(void) {
    H server = CreateNamedPipeW(path, 0x80003, 14, 1, 64, 64, 500, 0);
    CHECK(server != BAD, 2);
    inspect(server, 0);
    H client = CreateFileW(path, 0xc0000000, 0, 0, 3, 0, 0);
    CHECK(client != BAD, 3);
    inspect(server, 4);
    inspect(client, 8);
    CHECK(!ConnectNamedPipe(server, 0), 4);
    report[12] = GetLastError();
    CHECK(CreateFileW(path, 0x80000000, 0, 0, 3, 0, 0) == BAD, 5);
    report[13] = GetLastError();
    CHECK(!WaitNamedPipeW(path, 4), 6);
    report[14] = GetLastError();
    U n;
    CHECK(DisconnectNamedPipe(server), 7);
    CHECK(!ReadFile(client, report, 1, &n, 0), 8);
    report[15] = GetLastError();
    CHECK(CloseHandle(server) && CloseHandle(client), 10);
    CHECK(WriteFile(GetStdHandle(-11), report, sizeof report, &n, 0) && n == sizeof report, 11);
    ExitProcess(0);
}
