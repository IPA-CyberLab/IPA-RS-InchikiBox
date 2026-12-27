#include "../aqopen/api.h"
void start(void) {
    start_pair(0);
    get.event = ev();
    put.event = ev();
    pending(&get, data, 2);
    pending(&put, data + 2, 3);
    transmit("abcde", 5);
    ready(&get);
    ready(&put);
    sent();
    drop(get.event);
    drop(put.event);
    close_pair();
}
