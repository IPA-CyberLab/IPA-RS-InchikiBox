#include "../ioevent/api.h"
void start(void) {
    begin(1);
    H e = manual();
    Q start = 0;
    same(21);
    reset();
    CHECK(!awaited(NtWriteFile(file, e, notified, &stamp, &io, "ijk", 3, &start, 0), e), 57);
    same(22);
    note(WaitForSingleObject(e, 0));
    note(calls);
    drain(1);
    same(23);
    receive_at(0, 3);
    location();
    drop(e);
    done();
}
