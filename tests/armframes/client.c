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
API void RtlCaptureContext(Context *);
API D *RtlLookupFunctionEntry(Q, Q *, void *);
API void *RtlVirtualUnwind(D, Q, Q, D *, Context *, void **, Q *, void *);
// Examine the two frames while their own LR, FP and allocation are live.
// The same application also tests the actual return to its C caller.
extern void packed(void), full(void), returned_p(void), returned_f(void);
void start(void);
static Context context;
static volatile D n;
void observe(const Q *slots) {
    Q return_site = n ? (Q)returned_f : (Q)returned_p;
    Q fn = n ? (Q)full : (Q)packed;
    Q image = 0, frame = 0;
    D *row = RtlLookupFunctionEntry(return_site, &image, 0);
    CHECK(image && row && image + row[0] == fn, 21);
    RtlCaptureContext(&context);
    context.sp = (Q)slots;
    context.pc = return_site;
#ifdef __aarch64__
    context.x[29] = (Q)slots;
#endif
    void *data;
    CHECK(!RtlVirtualUnwind(0, image, return_site, row, &context, &data, &frame, 0), 22);
    CHECK(context.pc >= (Q)start && context.pc - (Q)start < 512, 23);
#ifdef __aarch64__
    CHECK(context.sp == (Q)&slots[2] && context.x[29] == slots[0], 24);
#else
    CHECK(context.sp == (Q)&slots[6] && context.pc == slots[5], 25);
#endif
    ++n;
}
void start(void) {
    packed();
    CHECK(n == 1, 26);
    full();
    CHECK(n == 2, 27);
    append("calls=2 walks=2 returns=2");
    finish(0);
}
