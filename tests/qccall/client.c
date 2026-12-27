#include "../qcpost/api.h"
void start(void) {
    open_port();
    SetLastError(0x2772);
    int ok = WriteFileEx(file, "abc", 3, &put, completed);
    note(ok);
    if (!ok)
        note(GetLastError());
    else
        drain(1);
    note(SleepEx(0, 1));
    note(calls);
    report(&put);
    take(0);
    location();
    close_port();
}
