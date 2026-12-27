#include "../apcqueue/api.h"
static H ready, arrived, release;
static void first(Q cookie) {
    note((U)cookie);
    CHECK(SetEvent(arrived), 23);
    note(WaitForSingleObject(release, 2000));
    note(3);
}
static U worker(H param) {
    CHECK(SetEvent(ready), 24);
    note(SleepEx(2000, 1));
    note(6);
    note(SleepEx(0, 1));
    return param == arrived ? 7 : 8;
}
void start(void) {
    ready = mark(0);
    arrived = mark(0);
    release = mark(0);
    H t = CreateThread(0, 0, worker, arrived, 0, 0);
    CHECK(t, 20);
    CHECK(WaitForSingleObject(ready, 2000) == 0, 21);
    queue(t, first, 1);
    CHECK(WaitForSingleObject(arrived, 2000) == 0, 22);
    note(2);
    queue(t, record, 4);
    queue(t, record, 5);
    CHECK(SetEvent(release), 25);
    joined(t);
    drop(t);
    drop(ready);
    drop(arrived);
    drop(release);
    finish();
}
