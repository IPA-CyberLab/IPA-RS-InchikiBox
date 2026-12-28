#include "../alarmcall/api.h"
static void denied(void) {
    H read = OpenWaitableTimerW(0x100000, 0, TIMER);
    CHECK(read && !SetWaitableTimer(read, &soon, 0, 0, 0, 0) && GetLastError() == 5, 41);
    CHECK(!CancelWaitableTimer(read) && GetLastError() == 5, 42);
    CHECK(CloseHandle(read), 43);
}
static void change(D step) {
    H set = OpenWaitableTimerW(2, 0, TIMER);
    CHECK(set && SetWaitableTimer(set, step ? &later : &soon, 0, 0, 0, 0), 44);
    if (step == 1)
        CHECK(CancelWaitableTimer(set), 45);
    CHECK(CloseHandle(set), 46);
}
#include "../useredit/runner.h"
