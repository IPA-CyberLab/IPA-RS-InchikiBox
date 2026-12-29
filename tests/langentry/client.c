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
// An RVA identifies a language handler in the same image. Its private
// data has no C scope table. The lookup must not invoke the handler.
extern void region(void), language(void);
extern D langData;
static Context context;
void start(void) {
    Q address = (Q)region, image = 0, frame = 0;
    D *row = RtlLookupFunctionEntry(address, &image, 0);
    CHECK(image && row && image + row[0] == address, 21);
    Q second = 0;
    D *target = RtlLookupFunctionEntry((Q)language, &second, 0);
    CHECK(target && target != row && image == second && image + target[0] == (Q)language, 22);
    __declspec(align(16)) volatile Q slots[10];
    slots[5] = (Q)start;
    RtlCaptureContext(&context);
    context.sp = (Q)slots;
    context.pc = address + 4;
#ifdef __aarch64__
    context.x[30] = (Q)start;
#endif
    void *data = 0;
    void *found = RtlVirtualUnwind(1, image, context.pc, row, &context, &data, &frame, 0);
    CHECK(found == (void *)language, 23);
    CHECK(data == &langData && *(D *)data == 0x49bc2317, 24);
    CHECK(context.pc == (Q)start, 25);
#ifdef __aarch64__
    CHECK(context.sp == (Q)&slots[2], 26);
#else
    CHECK(context.sp == (Q)&slots[6], 27);
#endif
    append("entries=2 handler=local data=");
    number(*(D *)data);
    finish(0);
}
