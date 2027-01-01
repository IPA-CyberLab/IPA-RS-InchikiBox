// Hold the original handle across two independent checkpoints. A different
// process reads the volume without seeing stdin or any of these handles.
#include "../filechange/api.h"
API const W *GetCommandLineW(void);
API Q GetStdHandle(D);
API int GetFileSizeEx(Q, Q *);
API int FlushFileBuffers(Q);
API int SetFileInformationByHandle(Q, D, const void *, D);
API int DuplicateHandle(Q, Q, Q, Q *, D, int, D);
static const W title[] = L"回復.bin";
static unsigned char data[128];
static void emit(const void *p, D bytes) {
    D n;
    CHECK(WriteFile(GetStdHandle(-11), p, bytes, &n, 0) && n == bytes, 1);
}
static void release_checkpoint(Q owner, char c) {
    CHECK(FlushFileBuffers(owner), 2);
    emit(&c, 1);
    char ack;
    D n;
    CHECK(ReadFile(GetStdHandle(-10), &ack, 1, &n, 0) && n == 1 && ack == c, 3);
}
static void write_once(void) {
    D n;
    for (D have = 0; have < sizeof data; have += n)
        CHECK(ReadFile(GetStdHandle(-10), data + have, sizeof data - have, &n, 0) && n &&
                  n <= sizeof data - have,
              4);
    Q f = CreateFileW(title, 0xc0010000, 7, 0, 1, 0x04000080, 0);
    CHECK(f != ~0ull && WriteFile(f, data, sizeof data, &n, 0) && n == sizeof data, 5);
    Q copy = 0;
    CHECK(DuplicateHandle(~0ull, f, ~0ull, &copy, 0, 0, 2), 6);
    D flags = 11;
    CHECK(SetFileInformationByHandle(f, 21, &flags, 4), 7);
    release_checkpoint(f, 'A');
    flags = 8;
    CHECK(SetFileInformationByHandle(copy, 21, &flags, 4) && CloseHandle(copy), 8);
    release_checkpoint(f, 'R');
    // The process still owns f. Broker teardown performs the last close.
}
void start(void) {
    const W *args = GetCommandLineW();
    D count = 0;
    while (args[count])
        ++count;
    CHECK(count >= 3 && args[count - 2] == ' ', 9);
    W mode = args[count - 1];
    if (mode == 'W') {
        write_once();
        ExitProcess(0);
    }
    Q f = CreateFileW(title, 0x80000000, 7, 0, 3, 128, 0);
    if (mode == 'A') {
        CHECK(f == ~0ull && GetLastError() == 2, 10);
        ExitProcess(0);
    }
    Q size;
    D n;
    CHECK(mode == 'R' && f != ~0ull && GetFileSizeEx(f, &size) && size == sizeof data, 11);
    CHECK(ReadFile(f, data, sizeof data, &n, 0) && n == sizeof data && CloseHandle(f), 12);
    emit(data, sizeof data);
    ExitProcess(0);
}
