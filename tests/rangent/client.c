// Compare event-only and APC completions without sharing a status block
// with Win32. Report callback arguments and timing at an alertable wait.
#include "../rangeevents/events.h"
typedef struct {
    Q status, n;
} Result;
typedef void (*Routine)(H, Result *, D);
API D NtLockFile(H, H, Routine, H, Result *, const Q *, const Q *, D, Byte, Byte);
API D NtUnlockFile(H, Result *, const Q *, const Q *, D);
API D SleepEx(D, int);
static Result outcome;
static volatile D calls, match, value;
static D token;
static void done(H context, Result *block, D reserved) {
    (void)reserved;
    match = context == &token && block == &outcome;
    value = (D)block->status;
    calls++;
}
static void attempt(H a, H b, D kind) {
    Io owner = {.offset = 2};
    H e = kind == 1 ? 0 : CreateEventW(0, 1, 0, 0);
    CHECK(kind == 1 || e, 7);
    CHECK(LockFileEx(a, 3, 0, 4, 0, &owner), 8);
    calls = match = value = 0;
    outcome = (Result){66, 77};
    Q at = 3, n = 2;
    note(NtLockFile(b, e, kind ? done : 0, kind ? &token : 0, &outcome, &at, &n, 0, 0, 1));
    note((D)outcome.status);
    note((D)outcome.n);
    note(WaitForSingleObject(e ? e : b, 0));
    note(calls);
    CHECK(UnlockFileEx(a, 0, 4, 0, &owner), 9);
    note(WaitForSingleObject(e ? e : b, 2000));
    note((D)outcome.status);
    note((D)outcome.n);
    note(calls);
    note(SleepEx(kind ? 500 : 0, 1));
    note(calls);
    note(match);
    note(value);
    transfer(a, 3, 1, 1);
    Result unlocked = {66, 77};
    note(NtUnlockFile(b, &unlocked, &at, &n, 0));
    note((D)unlocked.status);
    note((D)unlocked.n);
    transfer(a, 3, 1, 0);
    if (e)
        CHECK(CloseHandle(e), 10);
}
void start(void) {
    H a = create(), b = async_file();
    for (D i = 0; i < 3; i++)
        attempt(a, b, i);
    CHECK(CloseHandle(b) && CloseHandle(a) && DeleteFileW(path), 11);
    finish();
}
