// Exercise the runtime's private per-thread callback quota. This limit
// is not an assumption about the size of an APC queue on Windows.
#include "../alarmcall/api.h"
API D QueueUserAPC(void (*)(Q), H, Q);
API H GetCurrentThread(void);
API D SleepEx(D, int);
static volatile D sequence, fired;
static D timer_cookie;
static const Q due = 1;
static void count(Q n) {
    CHECK(n == sequence, 30);
    sequence++;
}
static __attribute__((aligned(16))) void alarm(H arg, D lo, D hi) {
    CHECK(arg == &timer_cookie && (lo || hi), 31);
    fired++;
}
static void fill(D n) {
    sequence = 0;
    for (D i = 0; i < n; i++)
        CHECK(QueueUserAPC(count, GetCurrentThread(), i), 32);
    CHECK(!QueueUserAPC(count, GetCurrentThread(), n) && GetLastError() == 8, 33);
}
void start(void) {
    H timer = CreateWaitableTimerW(0, 1, TIMER);
    CHECK(timer && SetWaitableTimer(timer, &later, 0, alarm, 0, 0) && CloseHandle(timer), 10);
    fill(64);
    CHECK(SleepEx(0, 1) == 192 && sequence == 64 && !fired, 11);
    mark('C');
    timer = CreateWaitableTimerW(0, 1, TIMER);
    H other = OpenWaitableTimerW(0x100002, 0, TIMER);
    H unrelated = CreateWaitableTimerW(0, 0, 0);
    CHECK(timer && other && unrelated, 12);
    CHECK(SetWaitableTimer(timer, &later, 0, alarm, 0, 0), 13);
    fill(63);
    CHECK(!SetWaitableTimer(unrelated, &due, 0, alarm, 0, 0) && GetLastError() == 8, 14);
    CHECK(WaitForSingleObject(unrelated, 0) == 258, 15);
    // Replacing this same object's registration needs no new entry.
    CHECK(SetWaitableTimer(other, &due, 0, alarm, &timer_cookie, 0), 16);
    CHECK(CloseHandle(other) && !WaitForSingleObject(timer, 3000), 17);
    CHECK(SleepEx(3000, 1) == 192 && sequence == 63 && fired == 1, 18);
    CHECK(CloseHandle(timer) && CloseHandle(unrelated), 19);
    mark('R');
    fill(64);
    CHECK(SleepEx(0, 1) == 192 && sequence == 64 && fired == 1, 20);
    mark('F');
    ExitProcess(0);
}
