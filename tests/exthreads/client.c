#include "../exwrite/api.h"
static H ready, go;
static U writer(H unused) {
    issuer = GetCurrentThreadId();
    CHECK(WriteFileEx(file, "123", 3, &put, completed), 51);
    CHECK(SetEvent(ready), 52);
    CHECK(!WaitForSingleObject(go, 1500), 53);
    note(calls);
    note(WaitForSingleObjectEx(ready, 1500, 1));
    return !unused && calls == 1 ? 51 : 52;
}
void start(void) {
    begin(1);
    ready = mark(0);
    go = mark(0);
    H thread = CreateThread(0, 0, writer, 0, 0, 0);
    CHECK(thread && !WaitForSingleObject(ready, 1500), 50);
    note(SleepEx(0, 1));
    note(calls);
    CHECK(SetEvent(go), 54);
    joined(thread);
    drop(go);
    drop(ready);
    drop(thread);
    issuer = GetCurrentThreadId();
    receive_at(0, 3);
    done();
}
