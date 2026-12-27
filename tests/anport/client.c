#include "../anwait/api.h"
void start(void) {
    start_pair(0);
    attach(file, Key);
    H event = 0;
    prepare();
    returned(NtReadFile(file, event, 0, &put, &state, data, 5, 0, 0));
    transmit("PORT", 4);
    take(1200);
    state_record();
    report(&put);
    drop(port);
    native_end(event);
}
