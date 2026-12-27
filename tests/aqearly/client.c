#include "../aqopen/api.h"
void start(void) {
    start_pair(0);
    get.event = ev();
    listen(&get);
    observe(&get);
    transmit("X", 1);
    put.event = ev();
    issued(ReadFile(file, data, 4, 0, &put));
    ready(&put);
    sent();
    drop(put.event);
    drop(get.event);
    close_pair();
}
