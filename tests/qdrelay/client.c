#include "../qcpost/api.h"
static H gate;
static U receiver(H arg) {
    CHECK(arg == &get && !WaitForSingleObject(gate, 1500), 70);
    SleepEx(20, 0);
    U n = 0;
    Q k = 0;
    Overlap *o = 0;
    CHECK(GetQueuedCompletionStatus(port, &n, &k, &o, 1750), 71);
    CHECK(o == &get && n == 4 && k == Key, 72);
    return 73;
}
void start(void) {
    open_port();
    issued(WriteFile(file, "test", 4, 0, &put));
    got(&put);
    gate = mark(0);
    H t = CreateThread(0, 0, receiver, &get, 0, 0);
    CHECK(t, 74);
    issued(ReadFile(file, data, 8, 0, &get));
    CHECK(SetEvent(gate), 75);
    result(&get, 1);
    joined(t);
    report(&get);
    note(data[0]);
    note(data[3]);
    drop(t);
    drop(gate);
    close_port();
}
