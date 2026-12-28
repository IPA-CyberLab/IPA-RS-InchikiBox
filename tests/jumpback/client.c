#include "../msipkg/output.h"
typedef __declspec(align(16)) struct {
#ifdef __aarch64__
    D flags, nzcv;
    Q x[31], sp, pc;
    B tail[640];
#else
    Q home[6];
    D flags;
    B control[68];
    Q gpr[4], sp, rest[11], pc;
    B tail[976];
#endif
} Context;
typedef struct {
    D code, flags;
    Q nested, ip;
    D count;
    Q args[15];
} Record;
typedef struct {
    Record *r;
    Context *c;
} Info;
API void RtlCaptureContext(Context *);
API D *RtlLookupFunctionEntry(Q, Q *, void *);
API void *RtlVirtualUnwind(D, Q, Q, D *, Context *, void **, Q *, void *);
API void RtlUnwindEx(Q, Q, Record *, Q, Context *, void *);
API D SetErrorMode(D);
API int UnhandledExceptionFilter(Info *);
typedef int (*Filter)(Info *);
API Filter SetUnhandledExceptionFilter(Filter);
static Context saved, caller, scratch;
static Record exception;
static volatile D trace, phase, filter_hits;
static Q frame;
static const Q mark = 0x2418171615543210ull;
static int examine(Info *info) {
    CHECK(info && info->r == &exception && info->c == &saved && info->r->code == 0xe0761234, 40);
    filter_hits++;
    return -1;
}
static void filters(void) {
    D old = SetErrorMode(2);
    RtlCaptureContext(&saved);
    exception.code = 0xe0761234;
    exception.ip = saved.pc;
    Info info = {&exception, &saved};
    Filter previous = SetUnhandledExceptionFilter(examine);
    D result = UnhandledExceptionFilter(&info);
    CHECK(SetUnhandledExceptionFilter(previous) == examine, 41);
    SetErrorMode(old);
    append("calls=");
    number(filter_hits);
    append(" action=");
    number(result);
}
__declspec(noinline) static void leave_inner(void) {
    __try {
        trace = trace * 10 + 1;
        RtlUnwindEx(frame, saved.pc, &exception, mark, &scratch, 0);
        ExitProcess(42);
    } __finally {
        trace = trace * 10 + (_abnormal_termination() ? 2 : 8);
    }
}
__declspec(noinline) static void leave_outer(void) {
    volatile Q guard = mark + 1;
    __try {
        leave_inner();
        ExitProcess(43);
    } __finally {
        trace = trace * 10 + (_abnormal_termination() && guard == mark + 1 ? 3 : 9);
    }
}
__declspec(noinline) static void target(void) {
    volatile Q guard = ~mark;
    RtlCaptureContext(&saved);
    Q value;
#ifdef __aarch64__
    __asm__ volatile("mov %0, x0" : "=r"(value)::"memory");
#else
    __asm__ volatile("movq %%rax, %0" : "=r"(value)::"memory");
#endif
    if (!phase) {
        Q base = 0;
        D *entry = RtlLookupFunctionEntry(saved.pc, &base, 0);
        CHECK(entry && base, 44);
        for (D i = 0; i < sizeof(Context) / 8; i++)
            ((volatile Q *)&caller)[i] = ((const Q *)&saved)[i];
        void *data = 0;
        CHECK(!RtlVirtualUnwind(0, base, saved.pc, entry, &caller, &data, &frame, 0) && frame, 45);
        phase = 1;
        leave_outer();
        ExitProcess(46);
    }
    CHECK(guard == ~mark, 47);
    append(" clean=");
    number(trace);
    append(" value=");
    number(value == mark);
    append(" flags=");
    number(exception.flags);
    append(" resumed=");
    number(scratch.pc == saved.pc && scratch.sp == saved.sp);
}
void start(void) {
    filters();
    target();
    finish(0);
}
