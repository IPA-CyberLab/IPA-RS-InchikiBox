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
// Invoke RtlVirtualUnwind from the body and inside a declared epilogue.
// The last case has no pops and ends in a two-byte tail branch.
extern void body(void), restore(void), leave(void), tail(void);
void start(void);
static Context context;
static void visit(Q address, D index) {
    Q image = 0, frame = 0;
    D *row = RtlLookupFunctionEntry(address, &image, 0);
    CHECK(image && row, 21);
    __declspec(align(16)) volatile Q slots[10];
    slots[0] = 0x1234;
    slots[1] = 0x4321;
    slots[4] = 0x1234;
    slots[5] = (Q)start;
    RtlCaptureContext(&context);
    context.pc = address;
#ifdef __aarch64__
    context.sp = (Q)&slots[index < 2 ? 0 : 2];
    context.x[19] = index < 2 ? 0 : 0xabcd;
    context.x[30] = (Q)start;
#else
    context.sp = (Q)&slots[index == 0 ? 0 : index == 1 ? 4 : 5];
    context.rest[7] = index < 2 ? 0 : 0xabcd;
#endif
    void *data;
    CHECK(!RtlVirtualUnwind(0, image, address, row, &context, &data, &frame, 0), 22);
    CHECK(context.pc == (Q)start, 23);
    Q expected = index < 2 ? 0x1234 : 0xabcd;
#ifdef __aarch64__
    CHECK(context.sp == (Q)&slots[2] && context.x[19] == expected, 30 + index);
#else
    CHECK(context.sp == (Q)&slots[6] && context.rest[7] == expected, 30 + index);
#endif
}
void start(void) {
    visit((Q)body, 0);
    visit((Q)restore, 1);
    visit((Q)leave, 2);
    visit((Q)tail, 3);
    append("body=1 restore=1 return=1 tail=1");
    finish(0);
}
