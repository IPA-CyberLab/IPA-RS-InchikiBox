#include "../aqopen/api.h"

void start(void) {
    start_pair(0);
    attach(file, Key);

    transmit("ABCDE", 5);
    outcome(ReadFile(file, data, 5, &size, &get));
    note(size);
    report(&get);
    take(1200);
    observe(&get);
    sent();
    drop(port);
    close_pair();
}
