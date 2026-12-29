// Test DLL. A guarded, dynamically resolved system call must preserve
// arguments, after TLS initialization on each attachment of this DLL.
typedef unsigned char B;
typedef int (*MachineQuery)(Q, W *, W *);
API __declspec(noreturn) void ExitProcess(D);
API Q GetModuleHandleW(const W *);
API MachineQuery GetProcAddress(Q, const char *);
// The seven function entry points in this self-authored DLL are in
// source order on the pinned LLVM targets. The assembler emits their
// RVAs, not host addresses. The three exported actions are 16-byte
// aligned and ES-eligible. Process-wide export suppression is off.
// There are no delay imports and no address-taken import thunks.
#undef ACTION
#define ACTION __declspec(dllexport) __attribute__((aligned(16))) D __stdcall
#define WITH_AUXILIARY_SLOTS
extern const B action_targets[];
__asm__(".section .rdata$gfids,\"dr\"\n"
        ".globl action_targets\n"
        "action_targets:\n"
        ".rva unavailable\n.byte 0\n"
        ".rva DllMain\n.byte 0\n"
        ".rva Machine\n.byte 2\n"
        ".rva Carry\n.byte 2\n"
        ".rva Cancel\n.byte 2\n"
        ".rva initialize\n.byte 0\n"
        ".rva resolve_machine\n.byte 0\n"
        ".text\n");
#define WITH_DISPATCH_SLOT
#define INITIAL_COOKIE 0x00002b992ddfa232ull
#include "../cfguard/policy.h"

#pragma section(".tls", read, write)
#pragma section(".tls$ZZZ", read, write)
__declspec(allocate(".tls")) B first;
__declspec(thread) volatile D marker = 0x81234432;
__declspec(allocate(".tls$ZZZ")) B end;
D _tls_index;
static void *volatile initialized;
static void initialize(void *base, D reason, void *reserved) {
    (void)reserved;
    if (reason == 1 && marker == 0x81234432 && cookie && cookie != INITIAL_COOKIE) {
        initialized = base;
        marker = 37;
    }
}
typedef void (*Callback)(void *, D, void *);
static Callback const callbacks[] = {initialize, 0};
const struct {
    void *begin, *end, *index;
    Callback const *list;
    D zero_fill, flags;
} _tls_used = {&first, &end, &_tls_index, callbacks, 0, 0};
static int guarded_attach(void *module) {
    if (initialized != module || marker != 37)
        return 0;
    marker = 41;
    return 1;
}
static int resolve_machine(Q process, W *guest, W *machine) {
    Q kernel = GetModuleHandleW(L"kernel32.dll");
    if (!kernel || marker != 41)
        return 0;
    MachineQuery query = GetProcAddress(kernel, "IsWow64Process2");
    if (!query)
        return 0;
    marker = 43;
    return query(process, guest, machine);
}
static MachineQuery volatile query_machine = resolve_machine;
