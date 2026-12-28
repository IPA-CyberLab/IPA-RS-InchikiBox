// Use the public 64-bit CONTEXT offsets. Probe independent start,
// middle, boundary and last entries in the immutable function table.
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
extern void leaves(void);
#ifdef __aarch64__
enum { Span = 20, Length = 16, Words = 2 };
#else
enum { Span = 16, Length = 10, Words = 3 };
#endif
static Context context;
static const D indexes[] = {0, 4095, 4096, 12288, 24575};
void start(void) {
    Q first = (Q)&leaves, base = 0;
    D *table = RtlLookupFunctionEntry(first, &base, 0);
    CHECK(table && base && base + table[0] == first, 21);
    for (D i = 0; i < sizeof indexes / sizeof indexes[0]; i++) {
        D index = indexes[i];
        Q at = first + index * Span;
        ((void (*)(void))at)();
        Q image = 0;
        D *row = RtlLookupFunctionEntry(at, &image, 0);
        CHECK(image == base && row == table + index * Words && image + row[0] == at, 22);
#ifdef __aarch64__
        CHECK(row[1] == 0x01000011, 23);
#else
        CHECK(image + row[1] == at + Length, 23);
#endif
        CHECK(RtlLookupFunctionEntry(at + Length - (Span == 20 ? 4 : 1), &image, 0) == row, 24);
        CHECK(!RtlLookupFunctionEntry(at + Length, &image, 0), 25);
        // Walk from the NOP following the allocation. Back the synthetic
        // frame with the current thread's stack, including the x64 return slot.
        __declspec(align(16)) volatile Q slots[10];
        slots[5] = first;
        RtlCaptureContext(&context);
        context.pc = at + 4;
        context.sp = (Q)slots;
#ifdef __aarch64__
        context.x[30] = first;
#endif
        void *data = 0;
        Q frame = 0;
        CHECK(!RtlVirtualUnwind(0, base, at + 4, row, &context, &data, &frame, 0), 26);
        CHECK(context.pc == first, 27);
#ifdef __aarch64__
        CHECK(context.sp == (Q)&slots[4], 28);
#else
        CHECK(context.sp == (Q)&slots[6], 28);
#endif
    }
    append("rows=24576 calls=5 gaps=5 walks=5");
    finish(0);
}
