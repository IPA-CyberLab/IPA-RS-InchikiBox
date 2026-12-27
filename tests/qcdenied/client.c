#include "../qcpost/api.h"
void start(void) {
    begin(1);
    drop(file);
    file = opened(0x80000000u, 3, 1);
    attach(file, Key);
    U n = 0x1212;
    SetLastError(0x2233);
    note(WriteFile(file, "no", 2, &n, &put));
    note(GetLastError());
    note(n);
    report(&put);
    take(0);
    location();
    close_port();
}
