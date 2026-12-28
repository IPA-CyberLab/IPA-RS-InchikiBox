// One cooperating thread in this process. Never access a host thread.
#include "../msipkg/output.h"
API Q CreateThread(void *, Q, D (*)(void *), void *, D, D *);
API D SuspendThread(Q);
API D ResumeThread(Q);
API D WaitForSingleObject(Q, D);
API D GetLastError(void);
API int SwitchToThread(void);
API int GetThreadContext(Q, void *);
API int SetThreadContext(Q, const void *);
API int GetExitCodeThread(Q, D *);
API Q CreateEventW(void *, D, D, const W *);
API D SetEvent(Q);
typedef __declspec(align(16)) struct {
#ifdef __aarch64__
    D flags, cpsr;
    Q reg[31], sp, pc;
    Q simd[64];
    D fpcr, fpsr;
    B tail[120];
#else
    Q home[6];
    D flags, mxcsr;
    W segments[6];
    D eflags;
    Q debug[6], reg[4], sp, more[11], pc;
    B floating[160];
    Q simd[32];
    B tail[560];
#endif
} Saved;
#ifdef __aarch64__
_Static_assert(sizeof(Saved) == 912, "ARM64 CONTEXT");
enum { Cpu = 0x400000, Full = Cpu | 7, Float = Cpu | 4 };
#else
_Static_assert(sizeof(Saved) == 1232, "AMD64 CONTEXT");
enum { Cpu = 0x100000, Full = Cpu | 11, Float = Cpu | 8 };
#endif
static volatile D ready, done, waiting;
static Q event;
static Saved here, after;
static D work(void *p) {
    CHECK(p == (void *)&here, 22);
    ready = 1;
    while (!done)
        SwitchToThread();
    waiting = 1;
    CHECK(!WaitForSingleObject(event, 5000), 23);
    return 73;
}
static void extra(Q t) {
    Saved *c = &after;
    c->flags = Float;
    c->pc = 0x9876;
    CHECK(GetThreadContext(t, c) && c->pc == 0x9876, 53);
    c->simd[20] ^= 0x1122334455667788ull;
    CHECK(SetThreadContext(t, c), 54);
    c->flags = Full;
    CHECK(GetThreadContext(t, c) && c->simd[20] == (here.simd[20] ^ 0x1122334455667788ull), 55);
    CHECK(c->sp == here.sp && c->pc == here.pc, 56);
    c->sp = 0;
    c->reg[3] ^= 0x1234;
    CHECK(!SetThreadContext(t, c) && GetLastError() == 87, 57);
    c->flags = Full;
    CHECK(GetThreadContext(t, c) && c->sp == here.sp && c->reg[3] == here.reg[3], 58);
    CHECK(SetThreadContext(t, &here), 59);
    c->flags = Cpu | 0x80;
    CHECK(!GetThreadContext(t, c) && GetLastError() == 50, 60);
    c->flags = Full;
    CHECK(!GetThreadContext(t, (B *)c + 1) && GetLastError() == 87, 61);
    CHECK(!GetThreadContext(~1ull, c), 62);
}
void start(void) {
    event = CreateEventW(0, 1, 0, 0);
    D id = 0;
    Q t = CreateThread(0, 0, work, &here, 4, &id);
    CHECK(event && t && id && !ready, 10);
    CHECK(SuspendThread(t) == 1 && ResumeThread(t) == 2 && !ready, 11);
    CHECK(WaitForSingleObject(t, 0) == 258, 12);
    CHECK(ResumeThread(t) == 1, 13);
    while (!ready)
        SwitchToThread();
    CHECK(SuspendThread(t) == 0 && SuspendThread(t) == 1, 14);
    here.flags = Full;
    CHECK(GetThreadContext(t, &here) && here.sp && here.pc, 15);
    CHECK(SetThreadContext(t, &here), 16);
    if (private_profile())
        extra(t);
    done = 1;
    CHECK(ResumeThread(t) == 2, 17);
    SwitchToThread();
    CHECK(!waiting && ResumeThread(t) == 1, 18);
    while (!waiting)
        SwitchToThread();
    CHECK(SuspendThread(t) == 0, 19);
    CHECK(SetEvent(event) && WaitForSingleObject(t, 0) == 258, 20);
    CHECK(ResumeThread(t) == 1 && !WaitForSingleObject(t, 5000), 21);
    D code = 0;
    CHECK(GetExitCodeThread(t, &code) && code == 73, 24);
    CHECK(CloseHandle(t) && CloseHandle(event), 25);
    if (private_profile())
        CHECK(SuspendThread(t) == 0xffffffffu && GetLastError() == 6, 26);
    append("nested=2 context=1 waited=1 exit=");
    number(code);
    finish(0);
}
