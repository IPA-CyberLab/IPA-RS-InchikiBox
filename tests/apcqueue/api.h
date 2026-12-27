// Private threads and unnamed events only. Never operate on another process.
typedef unsigned U;
typedef unsigned long long Q;
typedef void *H;
typedef void (*Routine)(Q);
#define API __declspec(dllimport)
API U GetLastError(void);
API void SetLastError(U);
API H GetStdHandle(U);
API int CloseHandle(H);
API int WriteFile(H, const void *, U, U *, H);
API H GetCurrentThread(void);
API U GetCurrentThreadId(void);
API H CreateEventW(H, int, int, const unsigned short *);
API int SetEvent(H);
API int ResetEvent(H);
API U WaitForSingleObject(H, U);
API U WaitForSingleObjectEx(H, U, int);
API U WaitForMultipleObjectsEx(U, const H *, int, U, int);
API U SignalObjectAndWait(H, H, U, int);
API U SleepEx(U, int);
API U QueueUserAPC(Routine, H, Q);
API H CreateThread(H, Q, U (*)(H), H, U, U *);
API U ResumeThread(H);
API int GetExitCodeThread(H, U *);
API __declspec(noreturn) void ExitThread(U);
API __declspec(noreturn) void ExitProcess(U);
API U NtWaitForSingleObject(H, unsigned char, const Q *);
API U NtWaitForMultipleObjects(U, const H *, U, unsigned char, const Q *);
API U NtDelayExecution(unsigned char, const Q *);
_Static_assert(sizeof(H) == 8 && sizeof(Q) == 8 && sizeof(U) == 4, "Windows ABI");
static U words[96];
static volatile U used;
static inline void note(U n) {
    U at = used;
    if (at >= 95)
        ExitProcess(99);
    words[at] = n;
    used = at + 1;
}
#define CHECK(test, code)                                                                          \
    do {                                                                                           \
        if (!(test))                                                                               \
            ExitProcess(code);                                                                     \
    } while (0)
static inline H mark(int state) {
    H h = CreateEventW(0, 0, state, 0);
    CHECK(h, 10);
    return h;
}
static inline void drop(H h) {
    CHECK(CloseHandle(h), 11);
}
static inline void queue(H thread, Routine routine, Q cookie) {
    CHECK(QueueUserAPC(routine, thread, cookie), 12);
}
static inline void record(Q cookie) {
    note((U)cookie);
}
static inline void same(Q cookie) {
    queue(GetCurrentThread(), record, cookie);
}
static inline void joined(H thread) {
    U status;
    CHECK(WaitForSingleObject(thread, 3000) == 0, 13);
    CHECK(GetExitCodeThread(thread, &status), 14);
    note(status);
}
static inline void finish(void) {
    U n;
    words[95] = used;
    CHECK(WriteFile(GetStdHandle(-11), words, sizeof words, &n, 0) && n == sizeof words, 15);
    ExitProcess(0);
}
