// Local-only message pipe. Each peer verifies the other's Windows PID,
// message boundaries and the portion copied on ERROR_MORE_DATA.
#include "base.h"
#ifdef INCLUDE_REMOTE_FLAG
#define TYPE_FLAGS 12u
#else
#define TYPE_FLAGS 4u
#endif
static const W path[] = L"\\\\.\\pipe\\InchikiBox発着2026";
void start(void) {
    H ready = CreateEventW(0, 0, 0, L"InchikiBox管準備2026");
    H sent = CreateEventW(0, 0, 0, L"InchikiBox管送信2026");
    H ack = CreateEventW(0, 0, 0, L"InchikiBox管応答2026");
    CHECK(ready && sent && ack, 1);
    U n = 0, flags = 0, max = 0, out = 0, in = 0;
    U me = GetCurrentProcessId(), other = 0, pid = 0;
    W text[5] = {0};
#ifdef WRITER
    H pipe = CreateNamedPipeW(path, 0x80003, 14, 1, 64, 64, 500, 0);
    CHECK(pipe != BAD && GetFileType(pipe) == 3, 2);
    CHECK(GetNamedPipeInfo(pipe, &flags, &out, &in, &max), 3);
    CHECK(flags == (TYPE_FLAGS | 1) && max == 1 && in >= 64 && out >= 64, 4);
    CHECK(SetEvent(ready), 5);
    CHECK(ConnectNamedPipe(pipe, 0) || GetLastError() == 535, 6);
    CHECK(GetNamedPipeClientProcessId(pipe, &other) && other && other != me, 7);
    CHECK(WriteFile(pipe, L"日本語", 6, &n, 0) && n == 6, 8);
    CHECK(WriteFile(pipe, &me, 4, &n, 0) && n == 4, 9);
    CHECK(SetEvent(sent) && FlushFileBuffers(pipe), 10);
    CHECK(ReadFile(pipe, &pid, 4, &n, 0) && n == 4 && pid == other, 11);
    CHECK(!ReadFile(pipe, text, 2, &n, 0) && GetLastError() == 234 && n == 2 && text[0] == 0x53d7,
          12);
    CHECK(ReadFile(pipe, text + 1, 8, &n, 0) && n == 2 && text[1] == 0x4fe1, 13);
    CHECK(SetEvent(ack), 14);
    CHECK(DisconnectNamedPipe(pipe), 15);
#else
    CHECK(!WaitForSingleObject(ready, 4000), 21);
    CHECK(WaitNamedPipeW(path, 2000), 22);
    H pipe = CreateFileW(L"\\\\.\\PIPE\\inchikibox発着2026", 0xc0000000, 0, 0, 3, 0, 0);
    CHECK(pipe != BAD && GetFileType(pipe) == 3, 23);
    CHECK(GetNamedPipeServerProcessId(pipe, &other) && other && other != me, 24);
    CHECK(GetNamedPipeInfo(pipe, &flags, &out, &in, &max) && flags == TYPE_FLAGS && max == 1, 25);
    CHECK(CreateFileW(path, 0x80000000, 0, 0, 3, 0, 0) == BAD && GetLastError() == 231, 26);
    U mode = 2;
    CHECK(SetNamedPipeHandleState(pipe, &mode, 0, 0), 27);
    CHECK(!WaitForSingleObject(sent, 4000), 28);
    U total = 0, left = 0;
    CHECK(PeekNamedPipe(pipe, text, 4, &n, &total, &left), 29);
    CHECK(n == 4 && total == 10 && left == 2 && text[0] == 0x65e5 && text[1] == 0x672c, 30);
    CHECK(!ReadFile(pipe, text, 4, &n, 0) && GetLastError() == 234 && n == 4, 31);
    CHECK(ReadFile(pipe, text + 2, 6, &n, 0) && n == 2 && text[2] == 0x8a9e, 32);
    CHECK(ReadFile(pipe, &pid, 4, &n, 0) && n == 4 && pid == other, 33);
    CHECK(WriteFile(pipe, &me, 4, &n, 0) && n == 4, 34);
    CHECK(WriteFile(pipe, L"受信", 4, &n, 0) && n == 4, 35);
    CHECK(!WaitForSingleObject(ack, 4000), 36);
#endif
    CHECK(CloseHandle(pipe) && CloseHandle(ready) && CloseHandle(sent) && CloseHandle(ack), 37);
    ExitProcess(0);
}
