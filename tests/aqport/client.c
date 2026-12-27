#include "../aqopen/api.h"
void start(void) {
    start_pair(0);
    attach(file, Key);
    pending(&get, data, 5);
    take(0);
    transmit("abc", 3);
    got(&get);
    observe(&get);
    sent();
    take(0);
    drop(port);
    close_pair();
}
