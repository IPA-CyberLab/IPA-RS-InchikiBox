// Handle rights, prior state, wait selection, completion in another thread
// and error preservation. No shared names or timing threshold is required.
typedef unsigned U;
typedef unsigned char Boolean;
typedef long long Time;
typedef void *H;
#define API __declspec(dllimport)
API H GetStdHandle(U);
API U GetLastError(void);
API void SetLastError(U);
API int CloseHandle(H);
API int WriteFile(H, const void *, U, U *, H);
API H CreateEventW(H, int, int, const unsigned short *);
API int SetEvent(H);
API int ResetEvent(H);
API U WaitForSingleObject(H, U);
API int ReleaseSemaphore(H, U, U *);
API H CreateThread(H, Time, U (*)(H), H, U, U *);
API int GetExitCodeThread(H, U *);
API __declspec(noreturn) void ExitProcess(U);
API U NtCreateEvent(H *, U, H, U, Boolean);
API U NtSetEvent(H, U *);
API U NtResetEvent(H, U *);
API U NtClearEvent(H);
API U NtCreateSemaphore(H *, U, H, U, U);
API U NtReleaseSemaphore(H, U, U *);
API U NtWaitForSingleObject(H, Boolean, const Time *);
API U NtWaitForMultipleObjects(U, const H *, U, Boolean, const Time *);
API U NtQuerySystemTime(Time *);
API U NtDelayExecution(Boolean, const Time *);
API U RtlNtStatusToDosError(U);
API U NtClose(H);
static Time immediate;
static const Time delay = -10000, second = -10000000;
static U output[96], used;
static void note(U value) {
    if (used >= 95)
        ExitProcess(99);
    output[used++] = value;
}
static U worker(H h) {
    if (NtDelayExecution(0, &delay))
        return 11;
    if (NtSetEvent(h, 0))
        return 12;
    return 42;
}
#define TEST(h) NtWaitForSingleObject((h), 0, &immediate)
#define ALL 0x1f0003
void start(void) {
    H pair[2], sem, locked, change, other;
    U prior = 99;
    SetLastError(0x31692548);
    note(NtCreateEvent(&pair[0], ALL, 0, 1, 1));
    note(NtCreateEvent(&pair[1], ALL, 0, 0, 0));
    if (output[0] || output[1])
        ExitProcess(1);
    note(GetLastError());
    note(NtWaitForMultipleObjects(2, pair, 0, 0, &immediate));
    note(TEST(pair[0]));
    note(TEST(pair[0]));
    note(NtSetEvent(pair[1], &prior));
    note(prior);
    note(NtSetEvent(pair[1], &prior));
    note(prior);
    note(TEST(pair[1]));
    note(WaitForSingleObject(pair[1], 0));
    note(NtWaitForMultipleObjects(2, pair, 1, 0, &immediate));
    note(SetEvent(pair[0]));
    note(NtWaitForMultipleObjects(2, pair, 0, 0, &immediate));
    note(TEST(pair[0]));
    note(TEST(pair[1]));
    note(NtResetEvent(pair[1], &prior));
    note(prior);
    note(NtResetEvent(pair[1], &prior));
    note(prior);
    note(TEST(pair[1]));
    note(SetEvent(pair[1]));
    note(NtClearEvent(pair[1]));
    note(TEST(pair[1]));
    note(NtCreateSemaphore(&sem, ALL, 0, 1, 3));
    note(NtReleaseSemaphore(sem, 2, &prior));
    note(prior);
    prior = 99;
    note(NtReleaseSemaphore(sem, 1, &prior));
    note(prior);
    note(WaitForSingleObject(sem, 0));
    note(TEST(sem));
    note(TEST(sem));
    note(TEST(sem));
    note(ReleaseSemaphore(sem, 1, &prior));
    note(prior);
    note(TEST(sem));
    prior = 99;
    note(NtReleaseSemaphore(sem, 0, &prior));
    note(prior);
    note(NtCreateSemaphore(&other, ALL, 0, 3, 2));
    note(NtCreateEvent(&locked, 0x100000, 0, 0, 1));
    note(TEST(locked));
    prior = 88;
    SetLastError(0x13572468);
    note(NtResetEvent(locked, &prior));
    note(prior);
    note(GetLastError());
    note(TEST(locked));
    note(ResetEvent(locked));
    note(GetLastError());
    note(NtCreateEvent(&change, 2, 0, 0, 0));
    note(NtSetEvent(change, 0));
    note(TEST(change));
    note(WaitForSingleObject(change, 0));
    note(GetLastError());
    note(NtClose(locked));
    note(CloseHandle(change));
    note(NtClose(sem));
    note(TEST(sem));
    H win = CreateEventW(0, 1, 0, 0);
    if (!win)
        ExitProcess(2);
    SetLastError(0x13572468);
    note(NtWaitForSingleObject(win, 0, &delay));
    note(GetLastError());
    Time now = 0;
    note(NtQuerySystemTime(&now));
    note(now > 0);
    note(NtWaitForSingleObject(win, 0, &now));
    note(NtDelayExecution(0, &delay));
    H thread = CreateThread(0, 0, worker, win, 0, 0);
    if (!thread)
        ExitProcess(3);
    SetLastError(0x12345678);
    note(NtWaitForSingleObject(win, 0, &second));
    note(GetLastError());
    note(NtWaitForSingleObject(thread, 0, &second));
    note(GetLastError());
    note(GetExitCodeThread(thread, &prior));
    note(prior);
    note(NtClose(thread));
    note(NtClose(win));
    note(CloseHandle(pair[0]));
    note(CloseHandle(pair[1]));
    static const U statuses[] = {0xc0000004, 0xc0000005, 0xc0000033, 0xc000007f, 0xc0000106,
                                 0xc000011f, 0xc0000243, 0xc0000047, 0x102};
    for (U i = 0; i < sizeof statuses / sizeof *statuses; i++)
        note(RtlNtStatusToDosError(statuses[i]));
    output[95] = used;
    U n = 0;
    if (!WriteFile(GetStdHandle(-11), output, sizeof output, &n, 0) || n != sizeof output)
        ExitProcess(98);
    ExitProcess(0);
}
