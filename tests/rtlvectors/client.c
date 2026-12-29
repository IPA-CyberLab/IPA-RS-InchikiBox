// Alternate registrations and removals across ntdll and kernel32.
// Only a private, continuable software exception is raised.
#include "../msipkg/output.h"
API Q GetModuleHandleW(const W *);
API Q GetProcAddress(Q, const char *);
typedef struct {
    const D *record;
    void *context;
} Info;
typedef int (*Handler)(const Info *);
typedef Q (*Add)(D, Handler);
typedef D (*Remove)(Q);
API Q AddVectoredExceptionHandler(D, Handler);
API Q AddVectoredContinueHandler(D, Handler);
API D RemoveVectoredExceptionHandler(Q);
API D RemoveVectoredContinueHandler(Q);
API void RaiseException(D, D, D, const Q *);
static volatile D trace;
static int accept(const Info *p) {
    if (!p || !p->record || *p->record != 0xe0420101)
        return 0;
    trace = 10 * trace + 2;
    return -1;
}
static int before(const Info *p) {
    if (p && p->record && *p->record == 0xe0420101)
        trace = 10 * trace + 1;
    return 0;
}
static int after(const Info *p) {
    if (p && p->record && *p->record == 0xe0420101)
        trace = 10 * trace + 3;
    return 0;
}
void start(void) {
    Q nt = GetModuleHandleW(L"ntdll.dll");
    Add add = (Add)GetProcAddress(nt, "RtlAddVectoredExceptionHandler");
    Add next = (Add)GetProcAddress(nt, "RtlAddVectoredContinueHandler");
    Remove del = (Remove)GetProcAddress(nt, "RtlRemoveVectoredExceptionHandler");
    Remove done = (Remove)GetProcAddress(nt, "RtlRemoveVectoredContinueHandler");
    CHECK(add && next && del && done, 1);
    Q a = AddVectoredExceptionHandler(0, accept);
    Q b = add(1, before);
    Q c = next(1, after);
    CHECK(a && b && c, 2);
    RaiseException(0xe0420101, 0, 0, 0);
    append("first=");
    number(trace);
    CHECK(del(a) && RemoveVectoredExceptionHandler(b) && RemoveVectoredContinueHandler(c), 3);
    trace = 0;
    a = add(0, accept);
    b = AddVectoredExceptionHandler(1, before);
    c = AddVectoredContinueHandler(1, after);
    CHECK(a && b && c, 4);
    RaiseException(0xe0420101, 0, 0, 0);
    append(" second=");
    number(trace);
    CHECK(RemoveVectoredExceptionHandler(a) && del(b) && done(c), 5);
    append(" removed=6");
    finish(0);
}
