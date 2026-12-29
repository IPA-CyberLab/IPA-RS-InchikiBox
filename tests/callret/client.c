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
extern D exercise(void);
extern void returning(void);
static Context ctx;
void start(void) {
    CHECK(exercise() == 1, 1);
    Q pc = (Q)returning, image = 0, frame = 0;
    D *row = RtlLookupFunctionEntry(pc, &image, 0);
    CHECK(image && row, 2);
    __declspec(align(16)) volatile Q words[10];
    words[0] = (Q)start;
    words[5] = 0;
    RtlCaptureContext(&ctx);
    ctx.pc = pc;
    ctx.sp = (Q)words;
#ifdef __aarch64__
    ctx.x[30] = (Q)start;
    Q after = (Q)words;
#else
    Q after = (Q)(words + 1);
#endif
    void *data;
    CHECK(!RtlVirtualUnwind(0, image, pc, row, &ctx, &data, &frame, 0), 3);
    CHECK(ctx.pc == (Q)start && ctx.sp - after <= 64, 4);
    append("clean=1 skip=");
    number((D)(ctx.sp - after));
    finish(0);
}
