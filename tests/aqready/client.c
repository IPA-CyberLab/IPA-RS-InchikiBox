#include "../aqopen/api.h"
void start(void) {
    start_pair(0);
    transmit("ABCD", 4);
    get.event = ev();
    U n = 0x7777;
    issued(ReadFile(file, data, 3, &n, &get));
    ready(&get);
    sent();
    put.event = ev();
    issued(WriteFile(file, "EF", 2, &n, &put));
    ready(&put);
    CHECK(ReadFile(peer, data, 3, &n, 0), 70);
    note(n);
    sent();
    drop(get.event);
    drop(put.event);
    close_pair();
}
