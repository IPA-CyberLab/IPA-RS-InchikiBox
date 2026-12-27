#include "../anwait/api.h"

void start(void) {
    start_pair(1);
    attach(file, Key);
    transmit("abc", 3);
    outcome(ReadFile(file, data, 2, &size, &get));
    note(size);
    report(&get);
    take(100);
    observe(&get);
    sent();
    drop(port);
    close_pair();
}
