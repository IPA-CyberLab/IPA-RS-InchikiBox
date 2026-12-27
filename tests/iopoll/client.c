#include "../ioevent/api.h"
void start(void) {
    begin(1);
    H e = manual();
    get.event = e;
    get.status = 259;
    get.bytes = 0x100;
    // Inspect only a zero-timeout query on a non-signaled private event.
    U n = 0x1234;
    SetLastError(0x5678);
    note(GetOverlappedResult(file, &get, &n, 0));
    note(GetLastError());
    note(n);
    SetLastError(0x5678);
    note(GetOverlappedResultEx(file, &get, &n, 0, 0));
    note(GetLastError());
    note(n);
    report(&get);
    issued(WriteFile(file, "xyz", 3, 0, &put));
    result(&put, 0);
    SetLastError(0x8765);
    note(GetOverlappedResultEx(file, &put, &n, 0, 0));
    note(GetLastError());
    note(n);
    drop(e);
    done();
}
