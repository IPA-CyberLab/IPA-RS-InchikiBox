#include "../aqopen/api.h"
static U producer(H arg) {
    CHECK(arg == &get, 70);
    CHECK(WaitForSingleObject(gate, 1200) == 0, 71);
    SleepEx(15, 0);
    transmit("XYZ", 3);
    return 72;
}
void start(void) {
    start_pair(0);
    get.event = ev();
    gate = mark(0);
    H thread = CreateThread(0, 0, producer, &get, 0, 0);
    CHECK(thread, 73);
    pending(&get, data, 4);
    CHECK(SetEvent(gate), 74);
    inspect(file, &get, 1800, 0);
    joined(thread);
    sent();
    drop(thread);
    drop(gate);
    drop(get.event);
    close_pair();
}
