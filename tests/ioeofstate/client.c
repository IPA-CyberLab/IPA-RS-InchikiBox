// Record the first return before waiting. The NT and Win32 completion
// paths can otherwise look identical after STATUS_PENDING is consumed.
#include "../ioevent/api.h"
static __attribute__((aligned(IO_COMPLETION_ALIGNMENT))) void completion(H token, Io *result,
                                                                         U reserved) {
    CHECK(GetCurrentThreadId() == issuer && token == &stamp && result == &io && !reserved, 71);
    calls++;
}
static void inspect(U mode, U where) {
    begin(mode != 2);
    H event = manual();
    calls = 0;
    reset();
    get = (Overlap){.offset = where, .event = event};
    data[0] = 0x55;
    Q pos = where;
    U first, count = 0x56789;
    if (!mode)
        first = NtReadFile(file, event, completion, &stamp, &io, data, 1, &pos, 0);
    else
        first = ReadFile(file, data, 1, &count, &get) ? 0 : GetLastError();
    // The result buffer and completion fields are only read once safe.
    U pending = first == (mode ? 997u : 259u);
    if (pending)
        CHECK(!WaitForSingleObject(event, 2000), 72);
    U final = first;
    if (pending) {
        if (!mode)
            final = io.status;
        else
            final = GetOverlappedResult(file, &get, &count, 0) ? 0 : GetLastError();
    }
    CHECK(final == (mode ? 38u : 0xc0000011u), 73);
    note(mode);
    note(where);
    note(first);
    note(final);
    note(!mode ? io.status : (U)get.status);
    note(!mode ? (U)io.count : (U)get.bytes);
    note(count);
    note(data[0]);
    note(WaitForSingleObject(event, 0));
    note(calls);
    note(SleepEx(0, 1));
    note(calls);
    location();
    note(pending);
    drop(event);
    drop(file);
    CHECK(DeleteFileW(path), 74);
}
void start(void) {
    for (U mode = 0; mode < 3; ++mode) {
        inspect(mode, 0);
        inspect(mode, mode ? 7 : 3);
    }
    finish();
}
