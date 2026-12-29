// The compiler's ordinary indirect call must remain checked even when
// the producer reserves five additional slots. They are never called by
// the Windows reference. The local negative test jumps to each in turn.
#include "../msipkg/output.h"
#define WITH_AUXILIARY_SLOTS
#define WITH_DISPATCH_SLOT
#include "../cfguard/policy.h"
typedef D (*Step)(D);
__declspec(noinline) static D step(D x) {
    return x * 7 + 2;
}
static Step volatile selected = step;
void start(void) {
    D value = selected(11);
    CHECK(value == 79, 30);
    const W *cmd = GetCommandLineW();
    D n = 0;
    while (cmd[n])
        ++n;
    if (n >= 2 && cmd[n - 2] == ' ' && cmd[n - 1] >= '0' && cmd[n - 1] < '5') {
        D slot = cmd[n - 1] - '0';
        Checker handler = *(Checker const volatile *)&auxiliary[slot];
        CHECK(handler, 31);
#ifdef __aarch64__
        __asm__ volatile("br %0" : : "r"(handler) : "memory");
#else
        __asm__ volatile("jmp *%0" : : "r"(handler) : "memory");
#endif
        ExitProcess(32);
    }
    append("reserved=5 call=");
    number(value);
    finish(0);
}
