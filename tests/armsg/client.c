#include "../aqopen/api.h"

void start(void) {
    start_pair(1);
    CHECK(ReadFileEx(file, data, 2, &get, completed), 60);
    transmit("ABC", 3);
    drain(1);
    get.event = ev();
    outcome(ReadFile(file, data + 2, 3, &size, &get));
    ready(&get);
    sent();
    drop(get.event);
    close_pair();
}
