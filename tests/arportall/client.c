#include "../aqopen/api.h"

void start(void) {
    start_pair(0);
    attach(file, Key);
    pending(&get, data, 2);
    pending(&put, data + 2, 2);
    outcome(CancelIo(file));
    take(1200);
    take(1200);
    observe(&get);
    observe(&put);
    sent();
    drop(port);
    close_pair();
}
