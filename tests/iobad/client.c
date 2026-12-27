#include "../ioevent/api.h"
void start(void) {
    begin(1);
    U n = 0x1234;
    put.event = file;
    SetLastError(0x4567);
    int ok = WriteFile(file, "klm", 3, &n, &put);
    U error = ok ? 0 : GetLastError();
    if (error == 997) {
        CHECK(WaitForSingleObject(file, 2000) == 0, 58);
        ok = GetOverlappedResult(file, &put, &n, 0);
        error = ok ? 0 : GetLastError();
    }
    note(ok);
    note(error);
    note(n);
    report(&put);
    location();
    CHECK(WriteFileEx(file, "abc", 3, &put, completed), 59);
    drain(1);
    note(put.event == file);
    location();
    done();
}
