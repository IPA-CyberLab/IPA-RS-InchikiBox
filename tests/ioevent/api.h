// The only name used for the native opens is the same test file in the
// private working directory. Status and Information are recorded separately.
#include "../exwrite/api.h"
typedef unsigned short W;
typedef struct {
    U status, pad;
    Q count;
} Io;
typedef struct {
    W length, max;
    const W *text;
} Text;
typedef struct {
    U size;
    H root;
    Text *name;
    U flags;
    H security, qos;
} Attr;
typedef void (*Notify)(H, Io *, U);
_Static_assert(sizeof(Io) == 16 && sizeof(Text) == 16 && sizeof(Attr) == 48, "NT file ABI");
API U NtCreateFile(H *, U, Attr *, Io *, Q *, U, U, U, U, H, U);
API U NtOpenFile(H *, U, Attr *, Io *, U, U);
API U NtReadFile(H, H, Notify, H, Io *, void *, U, const Q *, const U *);
API U NtWriteFile(H, H, Notify, H, Io *, const void *, U, const Q *, const U *);
API U NtQueryInformationFile(H, Io *, void *, U, U);
API U GetCurrentDirectoryW(U, W *);
static Io io;
static U stamp;
static inline void reset(void) {
    io = (Io){.status = 0x13579bdf, .count = 0x12345678};
    SetLastError(0x9988);
}
static inline void record_io(U status) {
    note(status);
    note(io.status);
    note((U)io.count);
    note(GetLastError());
}
// A cached operation may first return STATUS_PENDING. Record the actual
// status after waiting in that case. Never read a buffer still in use.
static inline U awaited(U status, H event) {
    if (status == 259) {
        CHECK(WaitForSingleObject(event ? event : file, 2000) == 0, 45);
        status = io.status;
        CHECK(status != 259, 46);
    }
    record_io(status);
    return status;
}
#ifdef IO_COMPLETION_ALIGNMENT
__attribute__((aligned(IO_COMPLETION_ALIGNMENT)))
#endif
static inline void
notified(H token, Io *result, U reserved) {
    note(GetCurrentThreadId() == issuer);
    note(token == &stamp);
    note(result == &io);
    note(reserved);
    note(io.status);
    note((U)io.count);
    calls++;
}
static inline H manual(void) {
    H e = CreateEventW(0, 1, 0, 0);
    CHECK(e, 47);
    return e;
}
static inline void event_round(H event, int apc) {
    Q pos = 2;
    reset();
    U status =
        NtWriteFile(file, event, apc ? notified : 0, apc ? &stamp : 0, &io, "DATA", 4, &pos, 0);
    CHECK(!awaited(status, event), 48);
    note(calls);
    if (event)
        note(WaitForSingleObject(event, 0));
    if (apc)
        drain(1);
    note(WaitForSingleObject(file, 0));
    note(SleepEx(0, 1));
    location();
    if (event)
        CHECK(ResetEvent(event), 49);
    pos = 3;
    reset();
    status = NtReadFile(file, event, apc ? notified : 0, apc ? &stamp : 0, &io, data, 8, &pos, 0);
    CHECK(!awaited(status, event), 50);
    note(calls);
    if (event)
        note(WaitForSingleObject(event, 0));
    if (apc)
        drain(2);
    note(WaitForSingleObject(file, 0));
    note(SleepEx(0, 1));
    for (U i = 0; i < 4; i++)
        note(data[i]);
    location();
    if (event)
        drop(event);
}
static inline void info(void) {
    U mode = 0x11112222;
    reset();
    record_io(NtQueryInformationFile(file, &io, &mode, 4, 16));
    note(mode);
    Q pos = 0x22221111;
    reset();
    record_io(NtQueryInformationFile(file, &io, &pos, 8, 14));
    note((U)pos);
}
static inline U nt_open(int create, U rights, U options) {
    W full[300];
    full[0] = full[3] = '\\';
    full[1] = full[2] = '?';
    U n = GetCurrentDirectoryW(260, full + 4);
    CHECK(n >= 3 && n < 260, 51);
    n += 4;
    full[n++] = '\\';
    for (U i = 0; path[i]; i++)
        full[n++] = path[i];
    full[n] = 0;
    Text name = {(W)(n * 2), (W)((n + 1) * 2), full};
    Attr attr = {48, 0, &name, 64, 0, 0};
    file = 0;
    issuer = GetCurrentThreadId();
    reset();
    U status = create ? NtCreateFile(&file, rights, &attr, &io, 0, 128, 3, 2, options, 0, 0)
                      : NtOpenFile(&file, rights, &attr, &io, 3, options);
    record_io(status);
    note(!!file);
    return status;
}
static inline void overlap_eof(int async) {
    begin(async);
    H event = manual();
    get.event = event;
    get.offset = 7;
    data[0] = 0x55;
    U n = 0x56789;
    SetLastError(0x6789);
    int ok = ReadFile(file, data, 3, &n, &get);
    U error = ok ? 0 : GetLastError();
    if (error == 997) {
        CHECK(WaitForSingleObject(event, 2000) == 0, 52);
        ok = GetOverlappedResult(file, &get, &n, 0);
        error = ok ? 0 : GetLastError();
    }
    note(ok);
    note(error);
    note(n);
    note(data[0]);
    note(WaitForSingleObject(event, 0));
    report(&get);
    if (get.status != 259) {
        result(&get, 0);
        result(&get, 1);
    }
    location();
    drop(event);
    done();
}
