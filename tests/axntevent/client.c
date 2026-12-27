#include "../anwait/api.h"

void start(void) {
    start_pair(0);
    attach(file, Key);
    H event = ev();
    prepare();
    returned(NtReadFile(file, event, 0, &put, &state, data, 5, 0, 0));
    transmit("odd", 3);
    awaited_pipe(event);
    take(150);
    state_record();
    report(&put);
    sent();
    drop(event);
    drop(port);
    close_pair();
}
