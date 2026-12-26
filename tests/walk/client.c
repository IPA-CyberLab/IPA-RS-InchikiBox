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
__declspec(dllimport) void *GetStdHandle(U32);
__declspec(dllimport) int WriteFile(void *, const void *, U32, U32 *, void *);
static U32 report[16];
static U64 slots[40];
static volatile U32 entered;
static __declspec(noinline) void inspect(U32 kind) {
    U64 back = (U64)__builtin_return_address(0);
    __try {
        RtlCaptureContext(&current);
        U64 base = 0, frame = 0, before = current.sp;
        U32 *entry = RtlLookupFunctionEntry(current.pc, &base, 0);
        if (!entry || !base)
            ExitProcess(1);
        for (U32 i = 0; i < 40; i++)
            ((volatile U64 *)slots)[i] = 0;
        void *data = 0;
        U64 function =
            (U64)RtlVirtualUnwind(kind, base, current.pc, entry, &current, &data, &frame, slots);
        if (current.pc != back || current.sp <= before || current.sp - before > 4096)
            ExitProcess(2);
        U32 changes = 0;
        for (U32 i = 0; i < 40; i++)
            if (slots[i]) {
                if (i >= 32 || slots[i] < before || slots[i] >= current.sp)
                    ExitProcess(3);
                changes |= 1u << i;
            }
        U32 *out = report + 4 * kind;
        out[0] = function ? function - base : 0;
        out[1] = data ? (U64)data - base : 0;
        out[2] = frame - before;
        out[3] = changes;
    } __except (1) {
        ExitProcess(4);
    }
    entered++;
}
void start(void) {
    for (U32 i = 0; i < 4; i++)
        inspect(i);
    U32 n;
    if (entered != 4 || !WriteFile(GetStdHandle(-11), report, sizeof report, &n, 0) ||
        n != sizeof report)
        ExitProcess(5);
    ExitProcess(0);
}
