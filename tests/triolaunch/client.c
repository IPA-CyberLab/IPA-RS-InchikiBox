// This single CRT-free PE runs as a launcher or one of its three children.
// The Windows comparison uses Launch.exe. Only the Linux policy tests use
// the additional names and exercise denials and cancellation.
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
} Pair;
#define API __declspec(dllimport)
API __declspec(noreturn) void ExitProcess(U);
API int CloseHandle(H);
API U GetLastError(void);
typedef unsigned long long Q;
API H GetStdHandle(U);
API int WriteFile(H, const void *, U, U *, H);
API int QueryPerformanceFrequency(Q *);
API int QueryPerformanceCounter(Q *);
API U WaitForSingleObject(H, U);
API U WaitForMultipleObjects(U, const H *, int, U);
API W *GetCommandLineW(void);
API U GetModuleFileNameW(H, W *, U);
API int QueryFullProcessImageNameW(H, U, W *, U *);
API int CreateProcessW(const W *, W *, H, H, int, U, H, const W *, Startup *, Pair *);
API U GetProcessId(H);
API U GetThreadId(H);
API U GetProcessIdOfThread(H);
API U GetCurrentProcessId(void);
API int GetExitCodeProcess(H, U *);
API int GetExitCodeThread(H, U *);
API U ResumeThread(H);
API int SetEnvironmentVariableW(const W *, const W *);
API U GetEnvironmentVariableW(const W *, W *, U);

static Startup startup = {.size = sizeof startup};
static Pair peer[3];
static H all[3];
static const W *programs[] = {L"Blue.exe", L"Green.exe", L"Red.exe"};
static W lines[3][32] = {L"Blue.exe \"青 01\"", L"Green.exe 緑", L"Red.exe 赤"};
static const W key[] = L"INCHIKIBOX_TRIO";
static const W restrict_key[] = L"INCHIKIBOX_TRIO_POLICY";
static const U codes[] = {0x12340042, 0x43210042, 0x00010042};
static W path[260];

static int same(const W *a, const W *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}
static const W *leaf(U n) {
    if (!n || n >= 260 || path[n])
        ExitProcess(90);
    while (n && path[n - 1] != '\\')
        --n;
    return path + n;
}
static void check(int ok, U code) {
    if (ok)
        return;
    // Do not abandon suspended processes on the comparison machine.
    for (U i = 0; i < 3; ++i)
        if (peer[i].thread) {
            ResumeThread(peer[i].thread);
            WaitForSingleObject(peer[i].process, 3000);
        }
    ExitProcess(code);
}
// Record a real timeout separately from a failed wait and a wrong exit
// value. Never read GetExitCodeThread more than once after termination.
static void wait_primary(U i) {
    U first = WaitForSingleObject(peer[i].thread, 0);
    if (!first)
        return;
    check(first == 258, 40 + i);
    Q before = 0, after = 0, frequency = 0;
    check(QueryPerformanceFrequency(&frequency) && frequency && QueryPerformanceCounter(&before),
          60);
    U waited = WaitForSingleObject(peer[i].thread, 2000);
    check(QueryPerformanceCounter(&after) && after >= before, 61);
    char row[] = "primary 0 first=258 wait_us=00000000\n";
    row[8] += i;
    U us = (U)((after - before) * 1000000 / frequency), wrote = 0;
    for (U j = 0; j < 8; j++) {
        row[sizeof(row) - 3 - j] += us % 10;
        us /= 10;
    }
    check(WriteFile(GetStdHandle(-11), row, sizeof(row) - 1, &wrote, 0) && wrote == sizeof(row) - 1,
          62);
    check(!waited, 63 + i);
}
static void run_child(U i) {
    W value[40];
    check(same(GetCommandLineW(), lines[i]), 50 + i);
    check(GetEnvironmentVariableW(key, value, 40) && same(value, programs[i]), 53 + i);
    check(GetEnvironmentVariableW(restrict_key, value, 40) == 1, 56);
    if (*value == '1') {
        Pair denied;
        check(!CreateProcessW(programs[(i + 1) % 3], 0, 0, 0, 0, 0, 0, 0, &startup, &denied) &&
                  GetLastError() == 5,
              57);
    }
    ExitProcess(codes[i]);
}
void start(void) {
    const W *self = leaf(GetModuleFileNameW(0, path, 260));
    for (U i = 0; i < 3; ++i)
        if (same(self, programs[i]))
            run_child(i);
    int pair = same(self, L"Pair.exe"), cancel = same(self, L"Cancel.exe");
    int policy = same(self, L"Exclusive.exe");
    check(pair || cancel || policy || same(self, L"Launch.exe"), 1);
    check(SetEnvironmentVariableW(restrict_key, policy ? L"1" : L"0"), 2);
    U count = pair ? 2 : 3;
    for (U i = 0; i < count; ++i) {
        check(SetEnvironmentVariableW(key, programs[i]), 3);
        check(CreateProcessW(programs[i], lines[i], 0, 0, 0, 4, 0, 0, &startup, peer + i), 4 + i);
        all[i] = peer[i].process;
    }
    check(SetEnvironmentVariableW(key, L"parent"), 7);
    for (U i = 0; i < count; ++i) {
        Pair *p = peer + i;
        check(p->pid && p->pid != GetCurrentProcessId() && p->tid, 8);
        check(GetProcessId(p->process) == p->pid && GetThreadId(p->thread) == p->tid &&
                  GetProcessIdOfThread(p->thread) == p->pid,
              9);
        U n = 260;
        check(QueryFullProcessImageNameW(p->process, 0, path, &n) && same(leaf(n), programs[i]),
              10 + i);
        for (U j = 0; j < i; ++j)
            check(peer[j].pid != p->pid && peer[j].tid != p->tid && peer[j].process != p->process &&
                      peer[j].thread != p->thread,
                  13);
        U code;
        check(GetExitCodeProcess(p->process, &code) && code == 259, 14);
        check(GetExitCodeThread(p->thread, &code) && code == 259, 15);
        check(WaitForSingleObject(p->thread, 0) == 258 && WaitForSingleObject(p->process, 0) == 258,
              16);
        if (policy) {
            Pair denied;
            check(!GetProcessId(p->thread) && !GetThreadId(p->process), 17);
            check(!CreateProcessW(programs[i], 0, 0, 0, 0, 0, 0, 0, &startup, &denied) &&
                      GetLastError() == 5,
                  18);
        }
    }
    if (cancel)
        ExitProcess(0);
    // Resume the last one first, then prove the others are still stopped.
    check(ResumeThread(peer[count - 1].thread) == 1, 19);
    check(WaitForMultipleObjects(count, all, 0, 6000) == count - 1, 20);
    for (U i = 0; i + 1 < count; ++i) {
        check(WaitForSingleObject(all[i], 0) == 258, 21);
        check(ResumeThread(peer[i].thread) == 1, 22);
    }
    check(WaitForMultipleObjects(count, all, 1, 6000) == 0, 23);
    for (U i = 0; i < count; ++i) {
        U code;
        check(GetExitCodeProcess(all[i], &code) && code == codes[i], 24 + i);
        wait_primary(i);
        check(GetExitCodeThread(peer[i].thread, &code), 43 + i);
        check(code != 259, 46 + i);
        check(code == codes[i], 27 + i);
        check(CloseHandle(peer[i].thread) && CloseHandle(all[i]), 30);
        peer[i].thread = 0;
        if (policy)
            check(!GetProcessId(all[i]) && GetLastError() == 6, 31);
    }
    ExitProcess(0);
}
