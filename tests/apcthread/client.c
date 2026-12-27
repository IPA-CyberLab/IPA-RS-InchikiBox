#include "../apcqueue/api.h"
// A suspended worker is still in this executable. Only its owner uses
// the thread handle. Do not rely on the numeric OS thread identifier.
static U id;
static void trace(Q cookie) {
    note(GetCurrentThreadId() == id);
    note((U)cookie);
    note((U)(cookie >> 32));
}
static U ordinary(H data) {
    note(4);
    note(GetCurrentThreadId() == id);
    note(SleepEx(0, 1));
    return data == &id ? 55 : 56;
}
void start(void) {
    H t = CreateThread(0, 0, ordinary, &id, 4, &id);
    CHECK(t, 20);
    queue(t, trace, 0x123400000001ull);
    queue(t, trace, 0x567800000002ull);
    queue(t, record, 3);
    note(used);
    CHECK(ResumeThread(t) == 1, 21);
    joined(t);
    SetLastError(0x22dd);
    note(QueueUserAPC(record, t, 99));
    note(GetLastError());
    drop(t);
    SetLastError(0x22dd);
    note(QueueUserAPC(record, 0, 100));
    note(GetLastError());
    finish();
}
