#include "../aqopen/api.h"
void start(void) {
    start_pair(1);
    get.event = ev();
    put.event = ev();
    pending(&get, data, 2);
    transmit("ABCDe", 5);
    ready(&get);
    sent();
    issued(ReadFile(file, data + 2, 4, 0, &put));
    ready(&put);
    sent();
    drop(get.event);
    drop(put.event);
    close_pair();
}
