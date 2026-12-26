// One executable acts as both launcher and child, including on Windows.
typedef unsigned U;
typedef unsigned short W;
typedef void *H;
typedef struct {
    U size;
    unsigned char zero[100];
} Startup;
typedef struct {
    H process, thread;
    U pid, tid;
} Child;
#define API __declspec(dllimport)
API U GetLastError(void);
API void SetLastError(U);
API __declspec(noreturn) void ExitProcess(U);
API int CloseHandle(H);
API H CreateEventW(H, int, int, const W *);
API int SetEvent(H);
API U WaitForSingleObject(H, U);
API U WaitForMultipleObjects(U, const H *, int, U);
API W *GetCommandLineW(void);
API U GetModuleFileNameW(H, W *, U);
API int CreateProcessW(const W *, W *, H, H, int, U, H, const W *, Startup *, Child *);
API U GetProcessId(H);
API U GetThreadId(H);
API U GetProcessIdOfThread(H);
API H GetCurrentProcess(void);
API U GetCurrentProcessId(void);
API int GetExitCodeProcess(H, U *);
API int GetExitCodeThread(H, U *);
API U ResumeThread(H);
#define CHECK(x, n)                                                                                \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
#define COMMAND L"family.exe \"日本語の子\""
static W command[] = COMMAND;
static const W event[] = L"InchikiBox起動連絡2026";
static const W file[] = L"family.exe";
static int same(const W *a, const W *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}
void start(void) {
    W image[260];
    U n = GetModuleFileNameW(0, image, 260);
    CHECK(n >= 10 && n < 260 && same(image + n - 10, file), 1);
    CHECK(GetProcessId(GetCurrentProcess()) == GetCurrentProcessId(), 2);
    W *cmd = GetCommandLineW();
    CHECK(cmd && *cmd, 3);
    SetLastError(0);
    H ready = CreateEventW(0, 0, 0, event);
    U existing = GetLastError();
    CHECK(ready, 4);
    if (same(cmd, COMMAND)) {
        CHECK(existing == 183 && SetEvent(ready) && CloseHandle(ready), 5);
        ExitProcess(0x12340042);
    }
    CHECK(existing == 0, 6);
    Startup s = {sizeof s};
    Child c;
    CHECK(!CreateProcessW(L"InchikiBox-absent-2026.exe", 0, 0, 0, 0, 0, 0, 0, &s, &c) &&
              GetLastError() == 2,
          7);
    CHECK(CreateProcessW(file, command, 0, 0, 0, 4, 0, 0, &s, &c), 8);
    CHECK(c.process && c.thread && c.pid && c.tid && c.pid != GetCurrentProcessId(), 9);
    CHECK(GetProcessId(c.process) == c.pid && GetThreadId(c.thread) == c.tid &&
              GetProcessIdOfThread(c.thread) == c.pid,
          10);
    U code;
    CHECK(GetExitCodeProcess(c.process, &code) && code == 259, 11);
    CHECK(GetExitCodeThread(c.thread, &code) && code == 259, 12);
    CHECK(WaitForSingleObject(c.process, 0) == 258 && WaitForSingleObject(ready, 0) == 258, 13);
    CHECK(ResumeThread(c.thread) == 1, 14);
    H all[3] = {ready, c.thread, c.process};
    CHECK(WaitForMultipleObjects(3, all, 1, 4000) == 0, 15);
    CHECK(GetExitCodeProcess(c.process, &code) && code == 0x12340042, 16);
    CHECK(GetExitCodeThread(c.thread, &code) && code == 0x12340042, 17);
    CHECK(CloseHandle(c.thread) && CloseHandle(c.process) && CloseHandle(ready), 18);
    ExitProcess(0);
}
