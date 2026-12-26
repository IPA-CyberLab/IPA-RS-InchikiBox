// Walk two real compiler-created frames in our own image, using only
// public CONTEXT fields and the Windows static function table APIs.
typedef unsigned int U32;
typedef unsigned long long U64;
typedef __declspec(align(16)) struct {
#if defined(__aarch64__)
    U32 flags, cpsr;
    U64 x[31], sp, pc;
    unsigned char tail[640];
#else
    U64 home[6];
    U32 flags;
    unsigned char control[68];
    U64 r[4], sp, remaining[11], pc;
    unsigned char tail[976];
#endif
} Ctx;
__declspec(dllimport) void RtlCaptureContext(Ctx *);
__declspec(dllimport) U32 *RtlLookupFunctionEntry(U64, U64 *, void *);
__declspec(dllimport) void *RtlVirtualUnwind(U32, U64, U64, U32 *, Ctx *, void **, U64 *, void *);
__declspec(dllimport) __declspec(noreturn) void ExitProcess(U32);
static Ctx current;
static U64 expected;
static volatile U32 complete;
static __declspec(noinline) void probe(void) {
    U64 pc = (U64)__builtin_return_address(0);
    RtlCaptureContext(&current);
    if (!current.pc || !current.sp || (current.sp & 15) || (current.flags & 3) != 3)
        ExitProcess(1);
    for (unsigned i = 0; i < 2; i++) {
        U64 base, frame, before = current.sp;
        void *data;
        U32 *entry = RtlLookupFunctionEntry(current.pc, &base, 0);
        if (!entry || !base || !*entry || base + *entry > current.pc)
            ExitProcess(2 + i);
        if (RtlVirtualUnwind(0, base, current.pc, entry, &current, &data, &frame, 0))
            ExitProcess(4 + i);
        if (current.sp <= before || (current.sp & 15))
            ExitProcess(6 + i);
        if (current.pc != (i ? expected : pc))
            ExitProcess(8 + i);
    }
    U64 unused;
    if (RtlLookupFunctionEntry(0, &unused, 0))
        ExitProcess(10);
    complete = 1;
}
static __declspec(noinline) void parent(void) {
    expected = (U64)__builtin_return_address(0);
    probe();
    complete += 2;
}
void start(void) {
    parent();
    ExitProcess(complete == 3 ? 0 : 11);
}
