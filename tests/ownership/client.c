// The first process owns a mutex until exit. Its peer must observe
// abandonment and acquire the same object after the two-way handshake.
typedef unsigned int U;
typedef unsigned short W;
typedef void *H;
#define API __declspec(dllimport)
API U GetLastError(void);
API void SetLastError(U);
API __declspec(noreturn) void ExitProcess(U);
API int CloseHandle(H);
API int WriteFile(H, const void *, U, U *, H);
API H GetStdHandle(U);
API H CreateEventW(H, int, int, const W *);
API int SetEvent(H);
API H CreateMutexW(H, int, const W *);
API int ReleaseMutex(H);
API H CreateSemaphoreW(H, int, int, const W *);
API int ReleaseSemaphore(H, int, int *);
API U WaitForSingleObject(H, U);
API U WaitForMultipleObjects(U, const H *, int, U);
#define CHECK(x, n)                                                                                \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
static void emit(char c) {
    U n;
    CHECK(WriteFile(GetStdHandle(-11), &c, 1, &n, 0) && n == 1, 14);
}
void start(void) {
    SetLastError(0);
    H lock = CreateMutexW(0, 1, L"InchikiBox二者所有2026");
    U existing = GetLastError();
    CHECK(lock, 1);
    H ready = CreateSemaphoreW(0, 0, 1, L"InchikiBox二者準備2026");
    H ack = CreateEventW(0, 0, 0, L"InchikiBox二者応答2026");
    H start = CreateEventW(0, 0, 0, L"InchikiBox二者開始2026");
    CHECK(ready && ack && start, 2);
    if (existing != 183) {
        emit('A');
        CHECK(SetEvent(start) && ReleaseSemaphore(ready, 1, 0), 3);
        CHECK(!WaitForSingleObject(ack, 4000), 4);
    } else {
        H pair[2] = {ready, start};
        CHECK(!WaitForMultipleObjects(2, pair, 1, 4000), 5);
        CHECK(WaitForSingleObject(lock, 0) == 258 && SetEvent(ack), 6);
        CHECK(WaitForSingleObject(lock, 4000) == 128, 7);
        emit('B');
        CHECK(ReleaseMutex(lock) && CloseHandle(lock), 8);
    }
    CHECK(CloseHandle(ready) && CloseHandle(ack) && CloseHandle(start), 9);
    ExitProcess(0);
}
