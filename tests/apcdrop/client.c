#include "../apcqueue/api.h"
static H ready, release;
static U worker(H param) {
    CHECK(SetEvent(ready), 21);
    note(WaitForSingleObject(release, 2000));
    note(SleepEx(0, 0));
    return param == ready ? 88 : 89;
}
void start(void) {
    ready = mark(0);
    release = mark(0);
    H t = CreateThread(0, 0, worker, ready, 0, 0);
    CHECK(t, 20);
    CHECK(WaitForSingleObject(ready, 2000) == 0, 22);
    queue(t, record, 41);
    queue(t, record, 42);
    CHECK(SetEvent(release), 23);
    joined(t);
    note(SleepEx(0, 1));
    drop(t);
    drop(ready);
    drop(release);
    finish();
}
