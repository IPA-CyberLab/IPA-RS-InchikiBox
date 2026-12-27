#include "../aqopen/api.h"
void start(void) {
    start_pair(0);
    get.event = ev();
    put.event = ev();
    pending(&get, data, 2);
    pending(&put, data + 2, 3);
    outcome(CancelIo(file));
    ready(&get);
    ready(&put);
    outcome(CancelIo(file));
    sent();
    drop(get.event);
    drop(put.event);
    close_pair();
}
