#include "api.h"
static H timer;
static void initial(void) {
    timer = CreateWaitableTimerW(0, 1, TIMER);
    CHECK(timer && WaitForSingleObject(timer, 0) == 258, 11);
}
static void verify(D step) {
    if (!step) {
        CHECK(!WaitForSingleObject(timer, 3000) && !WaitForSingleObject(timer, 0), 12);
    } else if (step == 1) {
        CHECK(WaitForSingleObject(timer, 1) == 258, 13);
    } else {
        CHECK(CloseHandle(timer), 14);
        CHECK(!OpenWaitableTimerW(0x100000, 0, TIMER) && GetLastError() == 2, 15);
        timer = CreateWaitableTimerW(0, 0, TIMER);
        CHECK(timer && GetLastError() != 183 && WaitForSingleObject(timer, 0) == 258, 16);
    }
}
#include "../usercall/drive.h"
