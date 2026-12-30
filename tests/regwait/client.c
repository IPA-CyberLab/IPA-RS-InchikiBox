// All events and callbacks belong to this process. A held callback makes
// the order of return, completion signalling and object consumption visible.
#include "api.h"
static H source, reached, leave, done;
static U caller;
static volatile U count, timeout, hold;
static CALLBACK void accept(H arg, unsigned char expired) {
    CHECK(arg == &source && GetCurrentThreadId() != caller, 30);
    timeout = expired;
    count++;
    if (hold) {
        CHECK(SetEvent(reached), 31);
        CHECK(!WaitForSingleObject(leave, 3000), 32);
    }
    CHECK(SetEvent(done), 33);
}
static void record_result(void) {
    CHECK(!WaitForSingleObject(done, 3000), 34);
    note(count);
    note(timeout);
}
static H request(U delay, U flags) {
    H reg = 0;
    CHECK(RegisterWaitForSingleObject(&reg, source, accept, &source, delay, flags) && reg, 35);
    return reg;
}
void start(void) {
    caller = GetCurrentThreadId();
    source = mark(0);
    reached = mark(0);
    leave = mark(0);
    done = mark(0);
    H closed = mark(0);
    H reg = request(~0u, Once);
    CHECK(SetEvent(source), 10);
    record_result();
    note(WaitForSingleObject(source, 0));
    note(!!UnregisterWaitEx(reg, JOIN));
    reg = RegisterWaitForSingleObjectEx(source, accept, &source, 0, Once);
    CHECK(reg && reg != JOIN, 11);
    record_result();
    note(!!UnregisterWaitEx(reg, JOIN));
    reg = request(15, Once);
    record_result();
    note(!!UnregisterWaitEx(reg, JOIN));
    reg = request(~0u, 0);
    for (U n = 0; n < 3; n++) {
        CHECK(SetEvent(source), 12);
        record_result();
    }
    note(!!UnregisterWaitEx(reg, JOIN));
    reg = request(~0u, Once);
    note(!!UnregisterWait(reg));
    CHECK(SetEvent(source), 13);
    note(WaitForSingleObject(source, 0));
    note(WaitForSingleObject(done, 0));
    // Both success and ERROR_IO_PENDING require waiting for the event.
    hold = 1;
    reg = request(~0u, 0);
    CHECK(SetEvent(source) && !WaitForSingleObject(reached, 3000), 14);
    int canceled = UnregisterWaitEx(reg, closed);
    U status = canceled ? 0 : GetLastError();
    note(!status || status == 997);
    note(WaitForSingleObject(closed, 0));
    CHECK(SetEvent(leave), 15);
    record_result();
    note(WaitForSingleObject(closed, 3000));
    CHECK(SetEvent(source), 16);
    note(WaitForSingleObject(source, 0));
    reg = request(~0u, 0);
    CHECK(SetEvent(source) && !WaitForSingleObject(reached, 3000), 17);
    canceled = UnregisterWait(reg);
    note(canceled ? 0 : GetLastError());
    CHECK(SetEvent(leave), 18);
    record_result();
    note(WaitForSingleObject(done, 0));
    drop(closed);
    drop(source);
    drop(done);
    drop(reached);
    drop(leave);
    finish();
}
