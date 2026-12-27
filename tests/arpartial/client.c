#include "../aqopen/api.h"

void start(void) {
    start_pair(1);
    get.event = ev();
    transmit("ABCD", 4);
    outcome(ReadFile(file, data, 1, &size, &get));
    note(size);
    ready(&get);
    outcome(ReadFile(file, data + 1, 3, &size, &get));
    note(size);
    ready(&get);
    sent();
    drop(get.event);
    close_pair();
}
