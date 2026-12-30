// The peer holds only its own handles to the named timer. This controller
// owns the wait, the callback and its completion event.
#include "../alarmcall/api.h"
typedef void (*Routine)(H, H, H, D);
API H CreateThreadpoolWait(Routine, H, H);
API void SetThreadpoolWait(H, H, const Q *);
API int SetThreadpoolWaitEx(H, H, const Q *, H);
API void CloseThreadpoolWait(H);
API void WaitForThreadpoolWaitCallbacks(H, int);
API void SetEventWhenCallbackReturns(H, H);
static H timer, watch, done;
static D caller;
static volatile D result, callbacks;
static __attribute__((aligned(16))) void receive(H instance, H context, H object, D status) {
    CHECK(instance && context == &timer && object == watch && GetCurrentThreadId() != caller, 41);
    callbacks++;
    result = status;
    SetEventWhenCallbackReturns(instance, done);
}
static void initial(void) {
    caller = GetCurrentThreadId();
    timer = CreateWaitableTimerW(0, 0, TIMER);
    watch = CreateThreadpoolWait(receive, &timer, 0);
    done = CreateEventW(0, 0, 0, 0);
    CHECK(timer && watch && done, 42);
    SetThreadpoolWait(watch, timer, 0);
}
static void verify(D step) {
    if (!step) {
        CHECK(!WaitForSingleObject(done, 3000), 43);
        CHECK(callbacks == 1 && result == 0 && WaitForSingleObject(timer, 0) == 258, 44);
        mark('S');
        SetThreadpoolWait(watch, timer, &later);
    } else if (step == 1) {
        CHECK(WaitForSingleObject(done, 10) == 258 && callbacks == 1, 45);
        CHECK(SetThreadpoolWaitEx(watch, 0, 0, 0), 46);
        mark('C');
    } else {
        SetThreadpoolWait(watch, timer, &soon);
        CHECK(!WaitForSingleObject(done, 3000), 47);
        CHECK(callbacks == 2 && result == 258, 48);
        WaitForThreadpoolWaitCallbacks(watch, 1);
        CloseThreadpoolWait(watch);
        CHECK(CloseHandle(done), 49);
        mark('T');
        // Keep the named timer alive until the service's exit check.
    }
}
#include "../usercall/drive.h"
