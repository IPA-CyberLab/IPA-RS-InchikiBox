#include "../aqopen/api.h"
void start(void) {
    start_pair(0);
    get.event = ev();
    pending(&get, data, 5);
    drop(peer);
    peer = 0;
    ready(&get);
    put.event = ev();
    U n = 0x1111;
    int ok = ReadFile(file, data, 2, &n, &put);
    U error = ok ? 0 : GetLastError();
    if (error == 997)
        ready(&put);
    else {
        note(ok);
        note(error);
        note(n);
        report(&put);
    }
    sent();
    drop(get.event);
    drop(put.event);
    close_pair();
}
