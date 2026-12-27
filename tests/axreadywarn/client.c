#include "../anwait/api.h"

void start(void) {
    start_pair(1);
    transmit("ABCDE", 5);
    SetLastError(0x5656);
    int ok = ReadFileEx(file, data, 3, &get, completed);
    U err = GetLastError();
    note(ok);
    note(err);
    report(&get);
    if (ok)
        drain(1);
    sent();
    close_pair();
}
