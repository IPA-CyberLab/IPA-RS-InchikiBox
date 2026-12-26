// Synchronous pipe I/O must not stall peer threads in the same process.
#include "../pipes/base.h"
API int CreatePipe(H *, H *, H, U);
API int GetNamedPipeHandleStateW(H, U *, U *, U *, U *, W *, U);
API int GetExitCodeThread(H, U *);
API void Sleep(U);
static const W path[] = L"\\\\.\\pipe\\InchikiBox従業員2026";
static H ready;
static U drain(H reader) {
    U n = 0, length = 0;
    unsigned char text[6];
    CHECK(SetEvent(ready), 20);
    while (length < 6) {
        CHECK(ReadFile(reader, text + length, 6 - length, &n, 0) && n && n <= 6 - length, 21);
        length += n;
    }
    CHECK(text[0] == 0xe5 && text[1] == 0x65 && text[2] == 0x2c && text[3] == 0x67 &&
              text[4] == 0x9e && text[5] == 0x8a,
          22);
    n = 123;
    CHECK(!ReadFile(reader, text, 1, &n, 0) && GetLastError() == 109 && !n, 23);
    return 42;
}
static U exchange(H ignored) {
    (void)ignored;
    Sleep(2);
    CHECK(WaitNamedPipeW(path, 500), 30);
    H h = CreateFileW(path, 0xc0000000, 0, 0, 3, 0, 0);
    CHECK(h != BAD, 31);
    U state = 1, n = 0, instances = 0, word = 0;
    CHECK(SetNamedPipeHandleState(h, &state, 0, 0), 32);
    CHECK(GetNamedPipeHandleStateW(h, &state, &instances, 0, 0, 0, 0) && (state & 3) == 1 &&
              instances == 1,
          33);
    CHECK(!ReadFile(h, &word, 4, &n, 0) && GetLastError() == 232 && !n, 34);
    state = 0;
    CHECK(SetNamedPipeHandleState(h, &state, 0, 0), 35);
    word = 0xace;
    CHECK(WriteFile(h, &word, 4, &n, 0) && n == 4, 36);
    CHECK(ReadFile(h, &word, 4, &n, 0) && n == 4 && word == 0xacf, 37);
    CHECK(CloseHandle(h), 38);
    return 43;
}
static void join(H thread, U expected) {
    U code;
    CHECK(!WaitForSingleObject(thread, 3000), 40);
    CHECK(GetExitCodeThread(thread, &code) && code == expected && CloseHandle(thread), 41);
}
void start(void) {
    H reader, writer;
    CHECK(CreatePipe(&reader, &writer, 0, 0), 1);
    CHECK(GetFileType(reader) == 3 && GetFileType(writer) == 3, 2);
    ready = CreateEventW(0, 0, 0, 0);
    H thread = CreateThread(0, 0, drain, reader, 0, 0);
    CHECK(ready && thread && !WaitForSingleObject(ready, 3000), 3);
    U n = 0;
    CHECK(WriteFile(writer, L"日", 2, &n, 0) && n == 2, 4);
    CHECK(WriteFile(writer, L"本語", 4, &n, 0) && n == 4, 5);
    CHECK(CloseHandle(writer), 6);
    join(thread, 42);
    CHECK(CloseHandle(reader) && CloseHandle(ready), 7);
    H server = CreateNamedPipeW(path, 0x80003, 8, 1, 128, 128, 1000, 0);
    CHECK(server != BAD, 8);
    thread = CreateThread(0, 0, exchange, 0, 0, 0);
    CHECK(thread && (ConnectNamedPipe(server, 0) || GetLastError() == 535), 9);
    U word = 0;
    CHECK(ReadFile(server, &word, 4, &n, 0) && n == 4 && word == 0xace, 10);
    word++;
    CHECK(WriteFile(server, &word, 4, &n, 0) && n == 4, 11);
    join(thread, 43);
    CHECK(DisconnectNamedPipe(server) && CloseHandle(server), 12);
    ExitProcess(0);
}
