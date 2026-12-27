#include "../ioevent/api.h"
void start(void) {
    begin(0);
    H e = manual();
    Q pos = 4;
    reset();
    U status = NtWriteFile(file, e, notified, &stamp, &io, "PQR", 3, &pos, 0);
    awaited(status, e);
    note(calls);
    note(WaitForSingleObject(e, 0));
    note(SleepEx(0, 1));
    note(calls);
    location();
    CHECK(ResetEvent(e), 60);
    reset();
    awaited(NtReadFile(file, e, 0, 0, &io, data, 3, &pos, 0), e);
    note(WaitForSingleObject(e, 0));
    note(data[0]);
    location();
    drop(e);
    done();
}
