// Only private kernel objects in this session. No system wakeup is requested.
#include "../msipkg/output.h"
API D GetLastError(void);
API Q CreateWaitableTimerExW(void *, const W *, D, D);
API Q CreateWaitableTimerExA(void *, const char *, D, D);
API Q CreateWaitableTimerW(void *, int, const W *);
API Q CreateWaitableTimerA(void *, int, const char *);
API Q OpenWaitableTimerW(D, int, const W *);
API Q OpenWaitableTimerA(D, int, const char *);
API int CancelWaitableTimer(Q);
API int SetWaitableTimer(Q, const Q *, D, void *, void *, int);
API int SetWaitableTimerEx(Q, const Q *, D, void *, void *, void *, D);
API D WaitForSingleObject(Q, D);
API D WaitForMultipleObjects(D, const Q *, D, D);
API Q CreateEventW(void *, int, int, const W *);
API int SetEvent(Q);
static const W name[] = L"Local\\IB-Timer-3040e1d3";
static const char other[] = "IB-Timer-3040e1d3";
static const Q later = 0ull - 600000000ull, soon = 0ull - 100000ull, past = 1;
static void more(void) {
    Q timer = CreateWaitableTimerExA(0, 0, 2, 0x1f0003);
    CHECK(timer, 45);
    CHECK(SetWaitableTimer(timer, &soon, 0, 0, 0, 1) && GetLastError() == 50, 46);
    CHECK(!WaitForSingleObject(timer, 3000), 47);
    CHECK(!SetWaitableTimer(timer, &soon, 0, (void *)1, 0, 0) && GetLastError() == 50, 48);
    CHECK(!SetWaitableTimerEx(timer, &soon, 0, 0, 0, 0, 1) && GetLastError() == 50, 49);
    CHECK(!SetWaitableTimer(timer, &soon, 0xffffffffu, 0, 0, 0) && GetLastError() == 87, 50);
    Q invalid = 1ull << 63;
    CHECK(!SetWaitableTimer(timer, &invalid, 0, 0, 0, 0) && GetLastError() == 87, 51);
    CHECK(CloseHandle(timer) && !CancelWaitableTimer(timer) && GetLastError() == 6, 52);
    CHECK(!CreateWaitableTimerExW(0, 0, 4, 0x1f0003) && GetLastError() == 87, 53);
    Q e = CreateEventW(0, 1, 0, 0);
    CHECK(e && !SetWaitableTimer(e, &soon, 0, 0, 0, 0) && GetLastError() == 6, 54);
    CHECK(CloseHandle(e), 55);
}
void start(void) {
    Q timer = CreateWaitableTimerExW(0, name, 1, 0x1f0003);
    CHECK(timer && GetLastError() != 183, 10);
    Q duplicate = CreateWaitableTimerA(0, 0, other);
    CHECK(duplicate && GetLastError() == 183, 11);
    Q wait = OpenWaitableTimerA(0x100000, 0, other);
    Q set = OpenWaitableTimerW(2, 0, name);
    CHECK(wait && set, 12);
    CHECK(!CreateEventW(0, 0, 0, name) && GetLastError() == 6, 13);
    CHECK(!SetWaitableTimer(wait, &soon, 0, 0, 0, 0) && GetLastError() == 5, 14);
    CHECK(WaitForSingleObject(set, 0) == 0xffffffffu && GetLastError() == 5, 15);
    CHECK(WaitForSingleObject(timer, 0) == 258, 16);
    CHECK(SetWaitableTimer(set, &soon, 0, 0, 0, 0), 17);
    CHECK(!WaitForSingleObject(wait, 3000) && !WaitForSingleObject(duplicate, 0), 18);
    CHECK(CancelWaitableTimer(set) && !WaitForSingleObject(wait, 0), 19);
    CHECK(SetWaitableTimerEx(set, &later, 0, 0, 0, 0, 0) && WaitForSingleObject(wait, 0) == 258,
          20);
    CHECK(CancelWaitableTimer(set) && WaitForSingleObject(timer, 1) == 258, 21);
    CHECK(CloseHandle(timer) && CloseHandle(wait) && CloseHandle(set) && CloseHandle(duplicate),
          22);
    CHECK(!OpenWaitableTimerW(0x100000, 0, name) && GetLastError() == 2, 23);
    Q sync = CreateWaitableTimerW(0, 0, 0);
    Q e = CreateEventW(0, 0, 0, 0);
    Q pair[] = {e, sync};
    CHECK(sync && e, 24);
    CHECK(SetWaitableTimer(sync, &past, 0, 0, 0, 0), 25);
    CHECK(WaitForMultipleObjects(2, pair, 1, 10) == 258, 26);
    CHECK(SetEvent(e) && !WaitForMultipleObjects(2, pair, 1, 3000), 27);
    CHECK(WaitForSingleObject(sync, 0) == 258 && WaitForSingleObject(e, 0) == 258, 28);
    CHECK(SetWaitableTimer(sync, &soon, 25, 0, 0, 0), 29);
    CHECK(WaitForMultipleObjects(2, pair, 0, 3000) == 1, 30);
    CHECK(!WaitForSingleObject(sync, 3000), 31);
    CHECK(CancelWaitableTimer(sync) && CloseHandle(sync) && CloseHandle(e), 32);
    if (private_profile())
        more();
    append("manual=1 auto=1 period=2 rights=1 cancel=1");
    finish(0);
}
