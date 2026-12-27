#include "../aqopen/api.h"
void start(void) {
    start_pair(0);
    get.event = ev();
    put.event = ev();
    CHECK(ReadFileEx(file, data, 8, &get, completed), 70);
    note(calls);
    note(SleepEx(0, 1));
    transmit("abcd", 4);
    drain(1);
    note(WaitForSingleObject(get.event, 0));
    sent();
    CHECK(WriteFileEx(file, "xy", 2, &put, completed), 71);
    drain(2);
    note(WaitForSingleObject(put.event, 0));
    U n;
    CHECK(ReadFile(peer, data, 8, &n, 0), 72);
    note(n);
    sent();
    drop(get.event);
    drop(put.event);
    close_pair();
}
