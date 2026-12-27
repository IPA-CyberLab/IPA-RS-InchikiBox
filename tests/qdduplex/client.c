#include "../qcpost/api.h"
static H gate;
static U answer(H arg) {
    CHECK(arg == &put && !WaitForSingleObject(gate, 1500), 70);
    U n = 0;
    Q k = 0;
    Overlap *o = 0;
    CHECK(GetQueuedCompletionStatus(port, &n, &k, &o, 1800), 71);
    CHECK(n == 12 && k == Key && o == &put, 72);
    post(14, ~k, &get);
    return 73;
}
void start(void) {
    new_port(1);
    post(7, 0, 0);
    CHECK(take(0), 74);
    gate = mark(0);
    H t = CreateThread(0, 0, answer, &put, 0, 0);
    CHECK(t, 75);
    post(12, Key, &put);
    CHECK(SetEvent(gate), 76);
    joined(t);
    take(0);
    drop(t);
    drop(gate);
    drop(port);
    finish();
}
