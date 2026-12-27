// One direct NT write and one alertable return. Check all pointers against
// PE-owned storage. No pointer supplied by a callback is dereferenced.
#include "../ioevent/api.h"
static __attribute__((aligned(IO_COMPLETION_ALIGNMENT))) void once(H ctx, Io *block, U reserved) {
    note(ctx == &stamp);
    note(block == &io);
    note(reserved);
    note(io.status);
    note((U)io.count);
    calls++;
}
void start(void) {
    begin(1);
    H e = manual();
    Q pos = 0;
    reset();
    U s = NtWriteFile(file, e, once, &stamp, &io, "N", 1, &pos, 0);
    CHECK(!awaited(s, e), 60);
    note(calls);
    note(SleepEx(1500, 1));
    note(calls);
    drop(e);
    done();
}
