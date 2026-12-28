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
// Vary the number of frames above a fixed target. Observe the output
// CONTEXT separately from the live return value and the resumed code.
static Context saved, caller, scratch;
static Q frame;
static volatile D phase;
static const Q mark = 0x1d9a5114ull;
static volatile Q guard_value = ~0x1d9a5114ull;
__declspec(noinline) static void hop(D remaining) {
    volatile Q live = remaining;
    if (remaining > 1)
        hop(remaining - 1);
    else
        RtlUnwindEx(frame, saved.pc, 0, mark, &scratch, 0);
    ExitProcess(32 + (D)live);
}
// The resumed instruction must not depend on a compiler-cached address
// from before RtlVirtualUnwind. Keep this measurement frame unoptimized.
__declspec(noinline) __attribute__((optnone)) static void target(D depth) {
    volatile Q guard = guard_value;
    phase = 0;
    RtlCaptureContext(&saved);
    Q returned;
#ifdef __aarch64__
    __asm__ volatile("mov %0, x0" : "=r"(returned)::"memory");
#else
    __asm__ volatile("movq %%rax, %0" : "=r"(returned)::"memory");
#endif
    if (!phase) {
        Q base = 0;
        D *row = RtlLookupFunctionEntry(saved.pc, &base, 0);
        CHECK(row && base, 44);
        for (D i = 0; i < sizeof(Context) / 8; i++) {
            ((volatile Q *)&caller)[i] = ((const Q *)&saved)[i];
            ((volatile Q *)&scratch)[i] = 0;
        }
        void *data = 0;
        CHECK(!RtlVirtualUnwind(0, base, saved.pc, row, &caller, &data, &frame, 0) && frame, 45);
        phase = 1;
        if (depth)
            hop(depth);
        else
            RtlUnwindEx(frame, saved.pc, 0, mark, &scratch, 0);
        ExitProcess(46);
    }
    CHECK(guard == guard_value, 47);
    CHECK(returned == mark, 48);
    D flags = (scratch.sp == saved.sp ? 1 : 0) | (scratch.pc == saved.pc ? 2 : 0) |
              (scratch.sp == caller.sp ? 4 : 0) | (scratch.pc == caller.pc ? 8 : 0);
#ifdef __aarch64__
    if (scratch.x[0] == mark)
        flags |= 16;
#else
    if (scratch.gpr[0] == mark)
        flags |= 16;
#endif
    number(flags);
    append(",");
    number(scratch.flags);
}
void start(void) {
    for (D i = 0; i <= 4; i++) {
        if (i)
            append("/");
        target(i);
    }
    finish(0);
}
