// Isolate names in the session and include this process ID. A and W must
// open the same object. Add a Japanese suffix on Windows code page 932.
typedef unsigned U;
typedef unsigned short W;
typedef void *H;
#define API __declspec(dllimport)
API U GetLastError(void);
API void SetLastError(U);
API U GetACP(void);
API U GetCurrentProcessId(void);
API H GetStdHandle(U);
API int CloseHandle(H);
API int WriteFile(H, const void *, U, U *, H);
API H CreateEventA(H, int, int, const char *);
API H CreateEventExA(H, const char *, U, U);
API H CreateEventExW(H, const W *, U, U);
API H OpenEventA(U, int, const char *);
API int SetEvent(H);
API int ResetEvent(H);
API H CreateMutexA(H, int, const char *);
API H CreateMutexExW(H, const W *, U, U);
API H CreateMutexExA(H, const char *, U, U);
API H OpenMutexA(U, int, const char *);
API int ReleaseMutex(H);
API H CreateSemaphoreA(H, U, U, const char *);
API H CreateSemaphoreExW(H, U, U, const W *, U, U);
API H CreateSemaphoreExA(H, U, U, const char *, U, U);
API H OpenSemaphoreA(U, int, const char *);
API int ReleaseSemaphore(H, U, U *);
API U SleepEx(U, int);
API U WaitForSingleObjectEx(H, U, int);
API U WaitForMultipleObjectsEx(U, const H *, int, U, int);
API U SignalObjectAndWait(H, H, U, int);
API H CreateThread(H, unsigned long long, U (*)(H), H, U, U *);
API U GetExitCodeThread(H, U *);
API __declspec(noreturn) void ExitProcess(U);
static char name[48] = "Local\\IbSession.";
static W wide[48];
static U data[96], used;
static H go, done;
static void note(U x) {
    if (used == 95)
        ExitProcess(98);
    data[used++] = x;
}
static void names(char tag) {
    U id = GetCurrentProcessId();
    U n = sizeof "Local\\IbSession." - 1;
    name[n++] = tag;
    for (U i = 0; i < 8; i++, id >>= 4)
        name[n++] = "0123456789abcdef"[id & 15];
    for (U i = 0; i < n; i++)
        wide[i] = name[i];
    if (GetACP() == 932) {
        name[n] = (char)0x93;
        name[n + 1] = (char)0xfa;
        name[n + 2] = 0;
        wide[n] = 0x65e5;
        wide[n + 1] = 0;
    } else
        wide[n] = name[n] = 0;
}
static U waiter(H param) {
    if (WaitForSingleObjectEx(param, 1000, 0))
        return 2;
    return SetEvent(done) ? 73 : 3;
}
#define WAIT(x) WaitForSingleObjectEx((x), 0, 0)
#define ALL 0x1f0003u
void start(void) {
    U n;
    names('e');
    SetLastError(0x77);
    H a = CreateEventExW(0, wide, 3, ALL);
    if (!a)
        ExitProcess(1);
    note(GetLastError());
    H b = CreateEventA(0, 0, 0, name);
    note(!!b);
    note(GetLastError());
    note(WAIT(a));
    note(WAIT(b));
    H ro = CreateEventExA(0, name, 0, 0x100000u);
    note(!!ro);
    note(GetLastError());
    note(ResetEvent(ro));
    note(GetLastError());
    note(WAIT(ro));
    note(ResetEvent(a));
    note(WAIT(b));
    H wo = OpenEventA(2, 0, name);
    note(!!wo);
    note(SetEvent(wo));
    note(WAIT(wo));
    note(GetLastError());
    note(WAIT(a));
    note(!!CreateMutexA(0, 0, name));
    note(GetLastError());
    note(CloseHandle(wo));
    note(CloseHandle(ro));
    note(CloseHandle(b));
    names('s');
    H s = CreateSemaphoreExW(0, 0, 2, wide, 0, ALL);
    if (!s)
        ExitProcess(2);
    b = CreateSemaphoreA(0, 1, 3, name);
    note(!!b);
    note(GetLastError());
    note(WAIT(b));
    note(SignalObjectAndWait(s, a, 0, 0));
    note(ResetEvent(a));
    note(SignalObjectAndWait(b, a, 0, 0));
    note(SignalObjectAndWait(b, a, 0, 0));
    note(GetLastError());
    ro = OpenSemaphoreA(0x100000u, 0, name);
    note(!!ro);
    note(ReleaseSemaphore(ro, 1, 0));
    note(GetLastError());
    note(WAIT(ro));
    wo = CreateSemaphoreExA(0, 0, 2, name, 0, 2);
    note(!!wo);
    note(GetLastError());
    note(WAIT(wo));
    note(GetLastError());
    note(ReleaseSemaphore(wo, 1, &n));
    note(n);
    H pair[2] = {a, s};
    note(WaitForMultipleObjectsEx(2, pair, 1, 0, 0));
    note(WaitForMultipleObjectsEx(2, pair, 0, 0, 0));
    note(SetEvent(a));
    note(WaitForMultipleObjectsEx(2, pair, 1, 0, 0));
    note(WAIT(s));
    note(CloseHandle(wo));
    note(CloseHandle(ro));
    note(CloseHandle(s));
    note(CloseHandle(b));
    names('m');
    H m = CreateMutexExW(0, wide, 1, 0x1f0001u);
    if (!m)
        ExitProcess(3);
    b = OpenMutexA(0x1f0001u, 0, name);
    note(!!b);
    note(SignalObjectAndWait(b, a, 0, 0));
    note(ReleaseMutex(m));
    note(GetLastError());
    H c = CreateMutexExA(0, name, 1, 0x1f0001u);
    note(!!c);
    note(GetLastError());
    note(WAIT(c));
    note(ReleaseMutex(m));
    note(CloseHandle(m));
    note(CloseHandle(b));
    note(CloseHandle(c));
    note(CloseHandle(a));
    note(SleepEx(0, 0));
    note(SleepEx(1, 0));
    go = CreateEventA(0, 0, 0, 0);
    done = CreateEventExA(0, 0, 0, ALL);
    H t = CreateThread(0, 0, waiter, go, 0, 0);
    if (!go || !done || !t)
        ExitProcess(4);
    note(SignalObjectAndWait(go, done, 1000, 0));
    note(WaitForSingleObjectEx(t, 1000, 0));
    note(GetExitCodeThread(t, &n));
    note(n);
    note(CloseHandle(t));
    note(CloseHandle(go));
    note(CloseHandle(done));
    data[95] = used;
    if (!WriteFile(GetStdHandle(-11), data, sizeof data, &n, 0) || n != sizeof data)
        ExitProcess(97);
    ExitProcess(0);
}
