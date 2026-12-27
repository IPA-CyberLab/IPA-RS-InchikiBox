#include "../qcpost/api.h"
static H ready;
static U receive(H arg) {
    CHECK(arg == &put && SetEvent(ready), 70);
    batch(2, 1500, 1);
    note(SleepEx(0, 1));
    return 71;
}
void start(void) {
    new_port(1);
    ready = mark(0);
    H t = CreateThread(0, 0, receive, &put, 0, 0);
    CHECK(t && !WaitForSingleObject(ready, 1500), 72);
    SleepEx(20, 0);
    queue(t, record, 712);
    joined(t);
    post(51, Key, &get);
    take(0);
    drop(t);
    drop(ready);
    drop(port);
    finish();
}
