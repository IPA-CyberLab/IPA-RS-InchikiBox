#include "../qcpost/api.h"
static H start_wait, ack;
static U reader(H arg) {
    CHECK(arg == &get, 70);
    for (U i = 0; i < 4; i++) {
        CHECK(SetEvent(start_wait), 71);
        CHECK(take(1800), 72);
        CHECK(SetEvent(ack), 73);
    }
    return size;
}
void start(void) {
    new_port(1);
    start_wait = mark(0);
    ack = mark(0);
    H t = CreateThread(0, 0, reader, &get, 0, 0);
    CHECK(t, 74);
    for (U i = 0; i < 4; i++) {
        CHECK(WaitForSingleObject(start_wait, 1500) == 0, 75);
        post(31 + i, Key + i, i & 1 ? &put : &get);
        CHECK(WaitForSingleObject(ack, 2000) == 0, 76);
    }
    joined(t);
    take(0);
    drop(t);
    drop(ack);
    drop(start_wait);
    drop(port);
    finish();
}
