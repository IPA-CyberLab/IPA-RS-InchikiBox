#include "../apcqueue/api.h"
static void leave(Q n) {
    note(2);
    ExitThread((U)n);
}
static U worker(H ptr) {
    note(1);
    queue(GetCurrentThread(), leave, 0x1234abcdu);
    same(3);
    note(SleepEx(0, 1));
    return ptr ? 4 : 5;
}
void start(void) {
    H t = CreateThread(0, 0, worker, 0, 0, 0);
    CHECK(t, 20);
    joined(t);
    note(SleepEx(0, 1));
    drop(t);
    finish();
}
