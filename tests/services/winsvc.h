typedef void *H;
typedef unsigned long D;
typedef unsigned short W;
typedef struct {
    D type, state, accepted, code, specific, checkpoint, hint;
} Status;
typedef struct {
    Status status;
    D pid, flags;
} Process;
_Static_assert(sizeof(Status) == 28 && sizeof(Process) == 36, "Win32 service ABI");
#define API __declspec(dllimport)
#define NAME L"IBoxTest-F64A19D5"
API __declspec(noreturn) void ExitProcess(D);
API D GetLastError(void);
API D GetCurrentThreadId(void);
API H GetStdHandle(D);
API int WriteFile(H, const void *, D, D *, void *);
API void Sleep(D);
API H CreateEventW(void *, int, int, const W *);
API D WaitForSingleObject(H, D);
API int CloseHandle(H);
API int SetEvent(H);
API H OpenSCManagerW(const W *, const W *, D);
API H OpenServiceW(H, const W *, D);
API int StartServiceW(H, D, const W **);
API int ControlService(H, D, Status *);
API int QueryServiceStatus(H, Status *);
API int QueryServiceStatusEx(H, D, void *, D, D *);
API int CloseServiceHandle(H);
typedef struct {
    const W *name;
    void (*entry)(D, W **);
} Dispatch;
API int StartServiceCtrlDispatcherW(Dispatch *);
API H RegisterServiceCtrlHandlerExW(const W *, D (*)(D, D, void *, void *), void *);
API int SetServiceStatus(H, const Status *);
#define CHECK(t, n)                                                                                \
    do {                                                                                           \
        if (!(t))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
#ifndef SILENT_SERVICE
static void mark(char c) {
    D n = 0;
    CHECK(WriteFile(GetStdHandle(-11), &c, 1, &n, 0) && n == 1, 90);
}
#endif
