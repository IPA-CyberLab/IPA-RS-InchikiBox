#include "../anwait/api.h"

void start(void) {
    start_pair(0);
    attach(file, Key);
    prepare();
    returned(NtReadFile(file, 0, 0, &put, &state, data, 3, 0, 0));
    outcome(CancelIo(file));
    take(1200);
    state_record();
    report(&put);
    sent();
    drop(port);
    close_pair();
}
