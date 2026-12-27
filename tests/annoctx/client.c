#include "../anwait/api.h"
void start(void) {
    start_pair(0);
    attach(file, Key);
    H event = ev();
    prepare();
    returned(NtReadFile(file, event, 0, 0, &state, data, 5, 0, 0));
    transmit("PORT", 4);
    awaited_pipe(event);
    take(0);
    state_record();
    report(&put);
    drop(port);
    native_end(event);
}
