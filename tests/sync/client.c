// Recursive ownership, abandonment, atomic wait-all, lowest-index wait-any,
// and rights on reopened handles. No global namespace or user resources.
typedef unsigned int U;
typedef unsigned short W;
typedef void *H;
#define API __declspec(dllimport)
API U GetLastError(void);
API __declspec(noreturn) void ExitProcess(U);
API int CloseHandle(H);
API H CreateEventW(H, int, int, const W *);
API H OpenEventW(U, int, const W *);
API int SetEvent(H);
API int ResetEvent(H);
API H CreateMutexW(H, int, const W *);
API H OpenMutexW(U, int, const W *);
API int ReleaseMutex(H);
API H CreateSemaphoreW(H, int, int, const W *);
API H OpenSemaphoreW(U, int, const W *);
API int ReleaseSemaphore(H, int, int *);
API U WaitForSingleObject(H, U);
API U WaitForMultipleObjects(U, const H *, int, U);
API H CreateThread(H, unsigned long long, U (*)(H), H, U, U *);
API void Sleep(U);
#define CHECK(x, n)                                                                                \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
static const W mutex_name[] = L"InchikiBox所有権2026", event_name[] = L"InchikiBox合図2026",
               semaphore_name[] = L"InchikiBox個数2026";
static H mutex, sem, gate;
static U work(H parent) {
    (void)parent;
    CHECK(!ReleaseMutex(mutex) && GetLastError() == 288, 31);
    CHECK(WaitForSingleObject(mutex, 0) == 0, 32);
    Sleep(12);
    CHECK(ReleaseSemaphore(sem, 1, 0), 33);
    CHECK(SetEvent(gate), 34);
    // Deliberately leave this private test mutex owned when returning.
    return 77;
}
void start(void) {
    H list[3];
    int previous;
    mutex = CreateMutexW(0, 1, mutex_name);
    CHECK(mutex, 1);
    H second = OpenMutexW(0x1f0001, 0, mutex_name);
    CHECK(second && !WaitForSingleObject(second, 0) && ReleaseMutex(mutex) && ReleaseMutex(second),
          2);
    CHECK(!ReleaseMutex(second) && GetLastError() == 288 && CloseHandle(second), 3);
    CHECK(!CreateEventW(0, 0, 0, mutex_name) && GetLastError() == 6, 4);
    gate = CreateEventW(0, 0, 1, event_name);
    H limited = OpenEventW(0x100000, 0, event_name);
    CHECK(gate && limited && !SetEvent(limited) && GetLastError() == 5, 5);
    sem = CreateSemaphoreW(0, 0, 2, semaphore_name);
    H change = OpenSemaphoreW(2, 0, semaphore_name);
    CHECK(sem && change && WaitForSingleObject(change, 0) == ~0u && GetLastError() == 5, 6);
    list[0] = limited;
    list[1] = sem;
    CHECK(WaitForMultipleObjects(2, list, 1, 2) == 258, 7);
    CHECK(WaitForSingleObject(gate, 0) == 0 && WaitForSingleObject(limited, 0) == 258, 8);
    CHECK(ReleaseSemaphore(change, 2, &previous) && previous == 0, 9);
    CHECK(!ReleaseSemaphore(sem, 1, 0) && GetLastError() == 298, 10);
    CHECK(SetEvent(gate) && WaitForMultipleObjects(2, list, 0, 0) == 0, 11);
    CHECK(WaitForMultipleObjects(2, list, 0, 0) == 1 && WaitForSingleObject(sem, 0) == 0, 12);
    CHECK(WaitForSingleObject(sem, 0) == 258, 13);
    H thread = CreateThread(0, 0, work, 0, 0, 0);
    CHECK(thread, 14);
    list[2] = thread;
    CHECK(WaitForMultipleObjects(3, list, 1, 4000) == 0, 15);
    CHECK(WaitForSingleObject(gate, 0) == 258 && WaitForSingleObject(sem, 0) == 258, 16);
    list[1] = mutex;
    CHECK(WaitForMultipleObjects(2, list, 0, 3000) == 129, 17);
    CHECK(ReleaseMutex(mutex) && CloseHandle(mutex), 18);
    CHECK(!OpenMutexW(0x100000, 0, mutex_name) && GetLastError() == 2, 19);
    CHECK(CloseHandle(thread) && CloseHandle(sem) && CloseHandle(change), 20);
    CHECK(CloseHandle(limited) && CloseHandle(gate), 21);
    ExitProcess(0);
}
