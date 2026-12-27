#include "../exwrite/api.h"
void start(void) {
    begin(1);
    send_at(0, "abc", 3);
    drop(file);
    file = opened(0x80000000u, 3, 1);
    put = (Overlap){0};
    SetLastError(0x6677);
    int ok = WriteFileEx(file, "?", 1, &put, completed);
    note(ok);
    if (ok)
        drain(calls + 1);
    else
        note(GetLastError());
    note(calls);
    note(SleepEx(0, 1));
    // EOF can be reported at submission or through a completion.
    get.offset = 100;
    data[0] = 0x55;
    SetLastError(0x6677);
    ok = ReadFileEx(file, data, 1, &get, completed);
    if (ok) {
        drain(calls + 1);
    } else {
        note(GetLastError());
    }
    note(data[0]);
    note(SleepEx(0, 1));
    location();
    done();
}
