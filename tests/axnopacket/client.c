#include "../anwait/api.h"

void start(void) {
    start_pair(0);
    attach(file, Key);
    prepare();
    returned(NtReadFile(file, 0, 0, 0, &state, data, 3, 0, 0));
    transmit("123", 3);
    awaited_pipe(file);
    take(0);
    sent();
    drop(port);
    close_pair();
}
