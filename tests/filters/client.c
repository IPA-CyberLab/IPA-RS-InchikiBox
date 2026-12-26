// The unhandled filter resumes our own application-defined software
// exception. There is no debugger, host fault or external process involved.
typedef void *H;
typedef unsigned long U;
typedef unsigned long long Q;
typedef struct {
    U code, flags;
    H parent, address;
    U count;
    Q args[15];
} Record;
typedef struct {
    Record *record;
    H context;
} Info;
typedef long (*Filter)(Info *);
#define API __declspec(dllimport)
API __declspec(noreturn) void ExitProcess(U);
API H GetStdHandle(U);
API int WriteFile(H, const void *, U, U *, H);
API U GetLastError(void);
API void SetLastError(U);
API U SetErrorMode(U);
API U GetErrorMode(void);
API U GetThreadErrorMode(void);
API int SetThreadErrorMode(U, U *);
API Filter SetUnhandledExceptionFilter(Filter);
API H AddVectoredExceptionHandler(U, Filter);
API U RemoveVectoredExceptionHandler(H);
API H AddVectoredContinueHandler(U, Filter);
API U RemoveVectoredContinueHandler(H);
API void RaiseException(U, U, U, const Q *);
API H CreateThread(H, Q, U (*)(H), H, U, U *);
API int CloseHandle(H);
API U WaitForSingleObject(H, U);
#define CHECK(x, n)                                                                                \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
static U report[16];
static volatile U trace;
static const Q cookie = 0x1234ccddeeff1122ull;
static int ours(Info *p) {
    return (p->record->code & ~3u) == 0xe1240200u && p->context && p->record->count == 1 &&
           p->record->args[0] == cookie;
}
static long first(Info *p) {
    if (!ours(p))
        return 0;
    trace = 10 * trace + 1;
    return p->record->code & 1 ? 0 : -1;
}
static long last(Info *p) {
    if (!ours(p))
        return 0;
    trace = 10 * trace + 7;
    report[10] = p->record->flags;
    return -1;
}
static long after(Info *p) {
    if (ours(p))
        trace = 10 * trace + 3;
    return 0;
}
static long before(Info *p) {
    if (!ours(p))
        return 0;
    trace = 10 * trace + 2;
    return p->record->code & 2 ? -1 : 0;
}
static U worker(H ignored) {
    (void)ignored;
    report[4] = GetThreadErrorMode();
    report[5] = GetErrorMode();
    CHECK(SetThreadErrorMode(1, 0), 11);
    report[6] = GetThreadErrorMode();
    return 0;
}
void start(void) {
    U saved = SetErrorMode(0x8003), prior = GetThreadErrorMode(), old = 9;
    report[0] = GetErrorMode();
    CHECK(SetThreadErrorMode(0x8001, &old), 1);
    report[1] = old == prior;
    report[2] = GetThreadErrorMode();
    SetLastError(901);
    report[3] = SetThreadErrorMode(4, 0) ? 1 : GetLastError();
    H h = CreateThread(0, 0, worker, 0, 0, 0);
    CHECK(h && !WaitForSingleObject(h, 4000) && CloseHandle(h), 2);
    report[7] = GetThreadErrorMode();
    CHECK(SetThreadErrorMode(old, 0), 3);
    Filter original = SetUnhandledExceptionFilter(first);
    report[8] = SetUnhandledExceptionFilter(last) == first;
    H v = AddVectoredExceptionHandler(0, first);
    H a = AddVectoredContinueHandler(0, after);
    H b = AddVectoredContinueHandler(1, before);
    CHECK(v && a && b, 4);
    for (U i = 0; i < 4; i++) {
        trace = 0;
        RaiseException(0xe1240200u + i, 0, 1, &cookie);
        report[11 + i] = trace;
    }
    CHECK(RemoveVectoredContinueHandler(b) && RemoveVectoredExceptionHandler(v), 5);
    trace = 0;
    RaiseException(0xe1240201u, 0, 1, &cookie);
    report[15] = trace;
    CHECK(RemoveVectoredContinueHandler(a), 6);
    report[9] = SetUnhandledExceptionFilter(original) == last;
    SetErrorMode(saved);
    U n;
    CHECK(WriteFile(GetStdHandle(-11), report, sizeof report, &n, 0) && n == sizeof report, 7);
    ExitProcess(0);
}
