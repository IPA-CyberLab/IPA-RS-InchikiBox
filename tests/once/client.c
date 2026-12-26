// API-set imports plus one-time callbacks which may block and be retried.
typedef unsigned U;
typedef unsigned long long Q;
typedef void *H;
typedef struct {
    Q state;
} Once;
typedef int (*Callback)(Once *, H, H *);
#define API __declspec(dllimport)
API __declspec(noreturn) void ExitProcess(U);
API U GetLastError(void);
API void SetLastError(U);
API H GetStdHandle(U);
API int WriteFile(H, const void *, U, U *, H);
API int CloseHandle(H);
API H CreateEventW(H, int, int, const unsigned short *);
API int SetEvent(H);
API H CreateThread(H, Q, U (*)(H), H, U, U *);
API U WaitForSingleObject(H, U);
API U WaitForMultipleObjects(U, const H *, int, U);
API void InitOnceInitialize(Once *);
API int InitOnceExecuteOnce(Once *, Callback, H, H *);
API int InitOnceBeginInitialize(Once *, U, int *, H *);
API int InitOnceComplete(Once *, U, H);
API int WaitOnAddress(volatile void *, void *, Q, U);
API void WakeByAddressSingle(void *);
API void WakeByAddressAll(void *);
#define CHECK(x, n)                                                                                \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
static U report[16], value, attempts;
static Once sync, async, callback;
static H started, competing, release, ready[3], consumed;
static U credit, total;
static int initialize(Once *address, H param, H *context) {
    CHECK(address == &callback && param == &value, 40);
    attempts++;
    if (attempts == 1) {
        SetLastError(4312);
        return 0;
    }
    CHECK(attempts == 2 && SetEvent(started), 41);
    CHECK(WaitForSingleObject(release, 3000) == 0, 42);
    value = 0x4223;
    *context = &value;
    return 1;
}
static U run_once(H arg) {
    H out = 0;
    if (arg)
        CHECK(SetEvent(competing), 44);
    CHECK(InitOnceExecuteOnce(&callback, initialize, &value, &out), 45);
    CHECK(out == &value && value == 0x4223, 46);
    return 0;
}
static U take(H arg) {
    CHECK(SetEvent(ready[(Q)arg]), 50);
    U zero = 0;
    for (;;) {
        U have = __atomic_load_n(&credit, __ATOMIC_ACQUIRE);
        if (have == 2)
            break;
        if (!have) {
            CHECK(WaitOnAddress(&credit, &zero, 4, 3000), 51);
            continue;
        }
        CHECK(have == 1, 52);
        if (__atomic_compare_exchange_n(&credit, &have, 0, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)) {
            CHECK(SetEvent(consumed), 53);
            break;
        }
    }
    __atomic_fetch_add(&total, 1, __ATOMIC_SEQ_CST);
    return 0;
}
static H event(void) {
    H h = CreateEventW(0, 0, 0, 0);
    CHECK(h, 60);
    return h;
}
void start(void) {
    Q a = 0, b = 0;
    SetLastError(1234);
    report[0] = WaitOnAddress(&a, &b, 3, 0);
    report[1] = GetLastError();
    SetLastError(1234);
    report[2] = WaitOnAddress(&a, &b, 8, 1);
    report[3] = GetLastError();
    for (U n = 1; n <= 8; n *= 2) {
        b = 1ull << (n * 8 - 8);
        if (WaitOnAddress(&a, &b, n, 0))
            report[4] |= n;
    }
    int pending = 19;
    H context = 0;
    InitOnceInitialize(&sync);
    SetLastError(1234);
    report[5] = InitOnceBeginInitialize(&sync, 1, &pending, &context);
    report[6] = GetLastError();
    report[7] = pending;
    CHECK(InitOnceBeginInitialize(&sync, 0, &pending, &context) && pending, 1);
    CHECK(InitOnceComplete(&sync, 4, 0), 2);
    CHECK(InitOnceBeginInitialize(&sync, 0, &pending, &context) && pending, 3);
    CHECK(InitOnceComplete(&sync, 0, &value), 4);
    CHECK(InitOnceBeginInitialize(&sync, 1, &pending, &context) && !pending && context == &value,
          5);
    CHECK(InitOnceBeginInitialize(&async, 2, &pending, 0) && pending, 6);
    CHECK(InitOnceBeginInitialize(&async, 2, &pending, 0) && pending, 7);
    CHECK(InitOnceComplete(&async, 2, &value), 8);
    SetLastError(1234);
    report[8] = InitOnceComplete(&async, 2, &attempts);
    report[9] = GetLastError();
    CHECK(InitOnceBeginInitialize(&async, 2, &pending, &context) && !pending && context == &value,
          9);
    SetLastError(1234);
    report[10] = InitOnceExecuteOnce(&callback, initialize, &value, &context);
    report[11] = GetLastError();
    started = event();
    competing = event();
    release = event();
    H workers[3];
    workers[0] = CreateThread(0, 0, run_once, 0, 0, 0);
    CHECK(workers[0] && !WaitForSingleObject(started, 3000), 10);
    workers[1] = CreateThread(0, 0, run_once, &value, 0, 0);
    CHECK(workers[1] && !WaitForSingleObject(competing, 3000), 11);
    CHECK(WaitForSingleObject(workers[1], 0) == 258, 12);
    CHECK(SetEvent(release) && !WaitForMultipleObjects(2, workers, 1, 3000), 13);
    context = 0;
    CHECK(InitOnceExecuteOnce(&callback, initialize, &value, &context) && context == &value, 14);
    report[12] = attempts;
    report[13] = value;
    CHECK(CloseHandle(workers[0]) && CloseHandle(workers[1]), 15);
    CHECK(CloseHandle(started) && CloseHandle(competing) && CloseHandle(release), 16);
    consumed = event();
    for (Q i = 0; i < 3; i++) {
        ready[i] = event();
        workers[i] = CreateThread(0, 0, take, (H)i, 0, 0);
        CHECK(workers[i] && !WaitForSingleObject(ready[i], 3000), 17);
    }
    __atomic_store_n(&credit, 1, __ATOMIC_RELEASE);
    WakeByAddressSingle(&credit);
    CHECK(!WaitForSingleObject(consumed, 3000), 18);
    report[14] = __atomic_load_n(&credit, __ATOMIC_ACQUIRE);
    __atomic_store_n(&credit, 2, __ATOMIC_RELEASE);
    WakeByAddressAll(&credit);
    CHECK(!WaitForMultipleObjects(3, workers, 1, 3000), 19);
    report[15] = __atomic_load_n(&total, __ATOMIC_ACQUIRE);
    for (Q i = 0; i < 3; i++)
        CHECK(CloseHandle(ready[i]) && CloseHandle(workers[i]), 20);
    CHECK(CloseHandle(consumed), 21);
    U n;
    CHECK(WriteFile(GetStdHandle(-11), report, sizeof report, &n, 0) && n == sizeof report, 22);
    ExitProcess(0);
}
