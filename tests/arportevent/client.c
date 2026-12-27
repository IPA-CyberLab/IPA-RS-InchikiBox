#include "../aqopen/api.h"

void start(void) {
    start_pair(0);
    attach(file, Key);
    H event = ev();
    get.event = (H)((Q)event | 0u);
    pending(&get, data, 4);
    transmit("abc", 3);
    note(WaitForSingleObject(event, 1000));
    observe(&get);
    take(1200);
    report(&get);
    sent();
    drop(event);
    drop(port);
    close_pair();
}
