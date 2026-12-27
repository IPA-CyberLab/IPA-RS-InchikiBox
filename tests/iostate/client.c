#include "../ioevent/api.h"
void start(void) {
    begin(1);
    H e = manual();
    note(WaitForSingleObject(file, 0));
    put.event = e;
    issued(WriteFile(file, "0", 1, 0, &put));
    result(&put, 0);
    note(WaitForSingleObject(file, 0));
    note(WaitForSingleObject(e, 0));
    CHECK(ResetEvent(e), 71);
    issued(ReadFile(file, data, 1, 0, &get));
    result(&get, 0);
    note(WaitForSingleObject(file, 0));
    put = (Overlap){.event = e};
    issued(WriteFile(file, "1", 1, 0, &put));
    result(&put, 0);
    note(WaitForSingleObject(file, 0));
    note(WaitForSingleObject(e, 0));
    send_at(0, "2", 1);
    note(WaitForSingleObject(file, 0));
    drop(e);
    done();
}
