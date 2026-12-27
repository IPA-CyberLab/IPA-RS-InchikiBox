#include "../aqopen/api.h"

void start(void) {
    start_pair(1);
    attach(file, Key);
    pending(&get, data, 2);
    transmit("ABCDE", 5);
    take(1200);
    observe(&get);
    outcome(ReadFile(file, data + 2, 3, &size, &put));
    note(size);
    take(1200);
    observe(&put);
    sent();
    drop(port);
    close_pair();
}
