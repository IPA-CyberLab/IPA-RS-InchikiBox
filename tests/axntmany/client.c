#include "../anwait/api.h"

void start(void) {
    start_pair(0);
    attach(file, Key);
    PipeIo other = {33, 66, 99};
    prepare();
    returned(NtReadFile(file, 0, 0, &put, &state, data, 2, 0, 0));
    note(NtReadFile(file, 0, 0, &get, &other, data + 2, 2, 0, 0));
    transmit("ABCD", 4);
    take(1200);
    take(1200);
    state_record();
    note(other.status);
    note(other.pad);
    wide(other.count);
    report(&put);
    report(&get);
    sent();
    drop(port);
    close_pair();
}
