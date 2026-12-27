#include "../ioevent/api.h"
void start(void) {
    begin(1);
    Q pos = 3;
    H event = manual();
    reset();
    U status = NtReadFile(file, event, notified, &stamp, &io, data, 1, &pos, 0);
    awaited(status, event);
    note(WaitForSingleObject(event, 0));
    note(SleepEx(0, 1));
    note(calls);
    drop(event);
    done();
}
