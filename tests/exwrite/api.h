// Only a regular file in the private working directory of this test.
#include "../apcqueue/api.h"
typedef struct {
    Q status, bytes;
    U offset, upper;
    H event;
} Overlap;
_Static_assert(sizeof(Overlap) == 32 && __builtin_offsetof(Overlap, event) == 24, "OVERLAPPED");
typedef void (*Complete)(U, U, Overlap *);
API H CreateFileW(const unsigned short *, U, U, H, U, U, H);
API int DeleteFileW(const unsigned short *);
API int SetFilePointerEx(H, Q, Q *, U);
API int GetFileSizeEx(H, Q *);
API H GetCurrentProcess(void);
API int DuplicateHandle(H, H, H, H *, U, int, U);
API int ReadFile(H, void *, U, U *, H);
API int WriteFileEx(H, const void *, U, Overlap *, Complete);
API int ReadFileEx(H, void *, U, Overlap *, Complete);
API int GetOverlappedResult(H, Overlap *, U *, int);
API int GetOverlappedResultEx(H, Overlap *, U *, U, int);
static const unsigned short path[] = u"受け渡し.bin";
static H file;
static U issuer;
static volatile U calls;
static Overlap put, get;
static unsigned char data[32];
static inline H opened(U access, U mode, int async) {
    H h = CreateFileW(path, access, 3, 0, mode, 0x80u | (async ? 0x40000000u : 0), 0);
    CHECK(h != (H)~0ull, 31);
    return h;
}
static inline void begin(int async) {
    file = opened(0xc0000000u, 1, async);
    issuer = GetCurrentThreadId();
}
static inline void done(void) {
    drop(file);
    CHECK(DeleteFileW(path), 32);
    finish();
}
static inline void location(void) {
    Q pos, size;
    CHECK(SetFilePointerEx(file, 0, &pos, 1), 33);
    CHECK(GetFileSizeEx(file, &size), 34);
    note((U)pos);
    note((U)size);
}
static inline void report(Overlap *o) {
    note((U)o->status);
    note((U)o->bytes);
    note(o->offset);
    note(o->upper);
}
static inline void completed(U error, U n, Overlap *o) {
    note(GetCurrentThreadId() == issuer);
    note(o == &get ? 2 : o == &put ? 1 : 0);
    note(error);
    note(n);
    report(o);
    calls++;
}
static inline void drain(U expected) {
    for (U i = 0; calls < expected && i <= expected; i++)
        CHECK(SleepEx(1500, 1) == 192, 35);
    CHECK(calls == expected, 36);
}
static inline void send_at(U pos, const char *bytes, U n) {
    put = (Overlap){.offset = pos};
    CHECK(WriteFileEx(file, bytes, n, &put, completed), 37);
    note(calls);
    drain(calls + 1);
}
static inline void receive_at(U pos, U n) {
    get = (Overlap){.offset = pos};
    CHECK(ReadFileEx(file, data, n, &get, completed), 38);
    note(calls);
    drain(calls + 1);
    CHECK(get.bytes <= sizeof data, 39);
    for (U i = 0; i < get.bytes; i++)
        note(data[i]);
}
static inline void result(Overlap *o, int extended) {
    U got = 0xabcdef;
    SetLastError(0x4321);
    int ok = extended ? GetOverlappedResultEx(file, o, &got, 1500, 0)
                      : GetOverlappedResult(file, o, &got, 1);
    if (!ok)
        note(GetLastError());
    note(ok);
    note(got);
    report(o);
}
// A cached operation may complete immediately or report ERROR_IO_PENDING.
// Both paths must have completed successfully by the time we consume data.
static inline void issued(int ok) {
    U e = ok ? 0 : GetLastError();
    CHECK(!e || e == 997, 40);
}
