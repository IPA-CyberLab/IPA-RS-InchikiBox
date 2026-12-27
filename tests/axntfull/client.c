#include "../anwait/api.h"

void start(void) {
    start_pair(0);
    attach(file, Key);
    prepare();
    returned(NtWriteFile(file, 0, 0, &put, &state, "hello", 5, 0, 0));
    take(1200);
    state_record();
    report(&put);
    drop(port);
    close_pair();
}
