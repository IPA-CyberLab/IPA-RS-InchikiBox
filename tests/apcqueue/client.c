#include "api.h"
static U main_id;
static void callback(Q cookie) {
    note((U)cookie);
    note(cookie >> 32);
    note(GetCurrentThreadId() == main_id);
    SetLastError(0x5731);
}
void start(void) {
    main_id = GetCurrentThreadId();
    SetLastError(0xabcd);
    note(QueueUserAPC(callback, GetCurrentThread(), 0x23456789abcdef01ull));
    note(GetLastError());
    same(2);
    same(3);
    note(used);
    note(SleepEx(0, 0));
    note(SleepEx(1, 0));
    note(used);
    SetLastError(0x3311);
    note(SleepEx(0, 1));
    note(GetLastError());
    note(SleepEx(0, 1));
    note(SleepEx(1, 1));
    finish();
}
