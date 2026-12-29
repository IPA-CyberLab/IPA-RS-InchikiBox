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
// Unwind from the final code region back to the caller. The AMD64
// version has two chained entries. ARM64 uses one ordinary packed frame.
extern void last(void);
static Context context;
void start(void) {
    Q address = (Q)last, image = 0, frame = 0;
    D *row = RtlLookupFunctionEntry(address, &image, 0);
    CHECK(image && row && image + row[0] == address, 21);
    __declspec(align(16)) volatile Q slots[10];
    Q restored = 0x4375800169428356ull;
    slots[0] = restored;
    slots[1] = 938;
    slots[3] = restored;
    slots[5] = (Q)start;
    RtlCaptureContext(&context);
    context.sp = (Q)slots;
    context.pc = address;
#ifdef __aarch64__
    context.pc += 4;
    context.x[19] = 321;
    context.x[30] = (Q)start;
#else
    context.gpr[3] = 321;
#endif
    void *data;
    CHECK(!RtlVirtualUnwind(0, image, context.pc, row, &context, &data, &frame, 0), 22);
    CHECK(context.pc == (Q)start, 23);
#ifdef __aarch64__
    CHECK(context.sp == (Q)&slots[2] && context.x[19] == restored && context.x[20] == 938, 24);
#else
    CHECK(context.sp == (Q)&slots[6] && context.gpr[3] == restored, 25);
#endif
    append("return=1 stack=1 nonvolatile=1");
    finish(0);
}
